#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/data_consent.hpp"
#include "aegis/assistant/read_only_assistant.hpp"
#include "editor/ai_privacy_settings.hpp"
#include "editor/assistant_chat.hpp"
#include "editor/assistant_entry_points.hpp"
#include "editor/scene_workspace.hpp"

// Service state and data consent in front of every question (US-33.4, srs.fr.33.21 to 33.27,
// with the order of 33.41 and the cancel rule of 33.42). Window-free: the consent dialog (F-11)
// draws request() and calls one of the four answers.
namespace editor {

// What the user allows for one question. Source code and telemetry are denied until allowed, so
// a category nobody decided about cannot leave the Editor.
class QuestionDataPolicy final : public aegis::assistant::DataTransmissionPolicy {
public:
    void allow(ProjectDataCategory category) noexcept;
    [[nodiscard]] bool allows(std::string_view dataCategory) const override;

private:
    bool sourceCode_ = false;
    bool telemetry_ = false;
};

// Sends a question whose context holds only what the user allowed.
class IApprovedQuestionSender {
public:
    virtual ~IApprovedQuestionSender() = default;
    [[nodiscard]] virtual SendOutcome
    sendApproved(aegis::assistant::Chat& chat, aegis::assistant::AssembledContext context,
                 const aegis::assistant::DataTransmissionPolicy& policy) = 0;
};

// One showing of the AI data consent dialog (srs.fr.33.24).
struct ConsentRequest {
    ProjectDataCategory category = ProjectDataCategory::SourceCode;
    aegis::assistant::CategoryDisclosure disclosure;
};

// "source code" or "telemetry".
[[nodiscard]] std::string_view dataCategoryLabel(ProjectDataCategory category);

// The only way from the chat to the AI service. It sends nothing while the service is offline,
// assembles the question once, asks for each category that needs consent, source code first, and
// passes on exactly the data the dialog listed. settings is null while no project is open; the
// service is then offline. Everything passed in must outlive it.
class ConsentingQuestionSender final : public IChatQuestionSender {
public:
    ConsentingQuestionSender(AiPrivacySettingsController* settings,
                             aegis::assistant::GroundedSources sources,
                             IApprovedQuestionSender& approved, ToastQueue& toasts);

    [[nodiscard]] SendOutcome send(aegis::assistant::Chat& chat,
                                   const aegis::assistant::GroundedQuestion& question) override;
    [[nodiscard]] std::optional<SendOutcome> takeDeferred(aegis::assistant::Chat& chat) override;
    void answerFinished(const aegis::assistant::AnswerResult& result) override;
    // srs.fr.33.47. Works offline too, since it sends nothing.
    [[nodiscard]] RequestPreview
    previewRequest(const aegis::assistant::Chat& chat,
                   const aegis::assistant::GroundedQuestion& question,
                   const std::vector<std::string>& shownCategories) const override;

    [[nodiscard]] bool isServiceConnected() const noexcept;
    // Why Send is disabled whatever the message says: "AI service unavailable", "Select a model"
    // or nothing (srs.fr.33.22, 33.29).
    [[nodiscard]] std::string_view sendDisabledReason() const noexcept;
    // Shows the "AI service unavailable" toast when the service is offline, and returns whether
    // it is. For entry points that only prepare a question (Ask about Selection).
    bool reportIfOffline();

    // The dialog to show now, or null.
    [[nodiscard]] const ConsentRequest* request() const noexcept;
    void allowOnce();   // srs.fr.33.25
    void alwaysAllow(); // srs.fr.33.26
    void deny();        // srs.fr.33.27
    void close();       // ✕ or Esc, srs.fr.33.42

private:
    static constexpr std::array<ProjectDataCategory, 2> order = {ProjectDataCategory::SourceCode,
                                                                 ProjectDataCategory::Telemetry};

    struct PendingQuestion {
        aegis::assistant::AssembledContext context;
        QuestionDataPolicy policy;
        // Index into `order` of the next category to decide; order.size() when all are.
        std::size_t next = 0;
        std::optional<ConsentRequest> request;
        bool closed = false;
    };

    // Decides every category that needs no dialog, up to the next one that does.
    void advance();
    [[nodiscard]] SendOutcome sendPending(aegis::assistant::Chat& chat);

    AiPrivacySettingsController* settings_;
    aegis::assistant::GroundedSources sources_;
    IApprovedQuestionSender& approved_;
    ToastQueue& toasts_;
    std::optional<PendingQuestion> pending_;
    // Where the running answer comes from, so a late failure never takes a new address offline.
    std::string askedAddress_;
};

// The entry points' sender (Diagnose Last Run, Ask AI about Component): puts the question and its
// contexts in the message box and sends it as Send does, so a question that cannot be sent stays
// there (srs.fr.33.22).
class ChatEntryPointSender final : public IConsentAwareQuestionSender {
public:
    explicit ChatEntryPointSender(AssistantChat& chat)
        : chat_(chat) {}

    void sendNewQuestion(AssistantQuestion question) override;

private:
    AssistantChat& chat_;
};

} // namespace editor
