#include "editor/question_consent.hpp"

#include <algorithm>
#include <utility>

#include "aegis/assistant/grounded/grounded_assistant.hpp"
#include "aegis/assistant/grounded/sent_request.hpp"

namespace editor {

namespace aa = aegis::assistant;

namespace {

constexpr std::string_view serviceUnavailable = "AI service unavailable";

// Assembling is not sending: nothing leaves the Editor before advance() has decided.
class AssembleEverything final : public aa::DataTransmissionPolicy {
public:
    [[nodiscard]] bool allows(std::string_view) const override { return true; }
};

[[nodiscard]] std::string_view categoryName(ProjectDataCategory category) {
    return category == ProjectDataCategory::SourceCode ? aa::sourceCodeCategory
                                                       : aa::telemetryCategory;
}

} // namespace

void QuestionDataPolicy::allow(ProjectDataCategory category) noexcept {
    (category == ProjectDataCategory::SourceCode ? sourceCode_ : telemetry_) = true;
}

bool QuestionDataPolicy::allows(std::string_view dataCategory) const {
    if (dataCategory == aa::sourceCodeCategory) {
        return sourceCode_;
    }
    if (dataCategory == aa::telemetryCategory) {
        return telemetry_;
    }
    return true;
}

std::string_view dataCategoryLabel(ProjectDataCategory category) {
    return category == ProjectDataCategory::SourceCode ? "source code" : "telemetry";
}

ConsentingQuestionSender::ConsentingQuestionSender(AiPrivacySettingsController* settings,
                                                   aa::GroundedSources sources,
                                                   IApprovedQuestionSender& approved,
                                                   ToastQueue& toasts)
    : settings_(settings)
    , sources_(sources)
    , approved_(approved)
    , toasts_(toasts) {
}

bool ConsentingQuestionSender::isServiceConnected() const noexcept {
    return settings_ != nullptr && settings_->isServiceConnected();
}

std::string_view ConsentingQuestionSender::sendDisabledReason() const noexcept {
    return isServiceConnected() ? settings_->sendDisabledReason() : serviceUnavailable;
}

bool ConsentingQuestionSender::reportIfOffline() {
    if (isServiceConnected()) {
        return false;
    }
    toasts_.push({ToastKind::Error, std::string(serviceUnavailable), {}});
    return true;
}

SendOutcome ConsentingQuestionSender::send(aa::Chat& chat, const aa::GroundedQuestion& question) {
    pending_.reset();
    if (reportIfOffline()) {
        return {};
    }
    if (const std::string_view reason = sendDisabledReason(); !reason.empty()) {
        return {nullptr, std::string(reason)};
    }
    aa::AssemblyResult assembled =
        aa::assembleContext(question, chat, sources_, AssembleEverything{});
    if (!assembled.succeeded()) {
        return {nullptr, std::move(assembled.error)};
    }
    pending_.emplace();
    pending_->context = std::move(*assembled.context);
    advance();
    if (pending_->request) {
        return {nullptr, {}, true};
    }
    return sendPending(chat);
}

RequestPreview
ConsentingQuestionSender::previewRequest(const aa::Chat& chat, const aa::GroundedQuestion& question,
                                         const std::vector<std::string>& shownCategories) const {
    aa::AssemblyResult assembled =
        aa::assembleContext(question, chat, sources_, AssembleEverything{});
    if (!assembled.succeeded()) {
        return {{}, {}, std::move(assembled.error)};
    }
    RequestPreview preview;
    aa::AssembledContext context = std::move(*assembled.context);
    for (const ProjectDataCategory category : order) {
        const std::string_view name = categoryName(category);
        const bool carried = !aa::discloseCategory(context, name).items.empty();
        const bool asks =
            carried && (settings_ == nullptr || settings_->settings().requiresConsent(category));
        if (asks) {
            preview.askedCategories.emplace_back(name);
        }
        const bool shown = std::find(shownCategories.begin(), shownCategories.end(), name) !=
                           shownCategories.end();
        if (!carried || (asks && !shown)) {
            context = aa::withoutCategory(std::move(context), name);
        }
    }
    const auto turn = aa::prepareTurn(std::move(context));
    preview.request = aa::describeRequest(turn->context, turn->contextDocument);
    return preview;
}

void ConsentingQuestionSender::advance() {
    PendingQuestion& question = *pending_;
    question.request.reset();
    for (; question.next < order.size(); ++question.next) {
        const ProjectDataCategory category = order[question.next];
        aa::CategoryDisclosure disclosure =
            aa::discloseCategory(question.context, categoryName(category));
        if (disclosure.items.empty()) {
            question.context =
                aa::withoutCategory(std::move(question.context), categoryName(category));
            continue;
        }
        if (settings_->settings().requiresConsent(category)) {
            question.request = ConsentRequest{category, std::move(disclosure)};
            return;
        }
        question.policy.allow(category);
    }
}

std::optional<SendOutcome> ConsentingQuestionSender::takeDeferred(aa::Chat& chat) {
    if (!pending_ || pending_->closed) {
        pending_.reset();
        return SendOutcome{};
    }
    if (pending_->request) {
        return std::nullopt;
    }
    return sendPending(chat);
}

SendOutcome ConsentingQuestionSender::sendPending(aa::Chat& chat) {
    PendingQuestion question = std::move(*pending_);
    pending_.reset();
    // The service may have gone offline while the dialog was open.
    if (reportIfOffline()) {
        return {};
    }
    askedAddress_ = settings_->settings().serviceAddress;
    return approved_.sendApproved(chat, std::move(question.context), question.policy);
}

void ConsentingQuestionSender::answerFinished(const aa::AnswerResult& result) {
    using engine::bridge::ServiceFailureKind;
    if (settings_ == nullptr || (result.failure != ServiceFailureKind::Unavailable &&
                                 result.failure != ServiceFailureKind::DeadlineExceeded)) {
        return;
    }
    const bool wasConnected = isServiceConnected();
    settings_->reportUnreachable(askedAddress_);
    if (wasConnected) {
        static_cast<void>(reportIfOffline());
    }
}

const ConsentRequest* ConsentingQuestionSender::request() const noexcept {
    return pending_ && pending_->request ? &*pending_->request : nullptr;
}

void ConsentingQuestionSender::allowOnce() {
    if (request() == nullptr) {
        return;
    }
    pending_->policy.allow(pending_->request->category);
    ++pending_->next;
    advance();
}

void ConsentingQuestionSender::alwaysAllow() {
    if (request() == nullptr) {
        return;
    }
    settings_->allowAlways(pending_->request->category);
    allowOnce();
}

void ConsentingQuestionSender::deny() {
    if (request() == nullptr) {
        return;
    }
    const std::string_view category = categoryName(pending_->request->category);
    pending_->context = aa::withoutCategory(std::move(pending_->context), category);
    pending_->context.withheldCategories.emplace_back(category);
    ++pending_->next;
    advance();
}

void ConsentingQuestionSender::close() {
    if (request() == nullptr) {
        return;
    }
    pending_->request.reset();
    pending_->closed = true;
}

void ChatEntryPointSender::sendNewQuestion(AssistantQuestion question) {
    chat_.importEntryPoint(std::move(question.text), question.contexts);
    static_cast<void>(chat_.send());
}

} // namespace editor
