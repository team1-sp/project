#include "aegis/assistant/grounded/answer_blocks.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "aegis/assistant/grounded/answer_format.hpp"

namespace aegis::assistant {
namespace {

constexpr std::string_view listMark = "- ";

[[nodiscard]] std::string_view trimmed(std::string_view text) {
    constexpr std::string_view space = " \t\r\n";
    const std::size_t begin = text.find_first_not_of(space);
    if (begin == std::string_view::npos) {
        return {};
    }
    return text.substr(begin, text.find_last_not_of(space) - begin + 1);
}

[[nodiscard]] std::vector<std::string_view> linesOf(std::string_view text) {
    std::vector<std::string_view> lines;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        lines.push_back(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    }
    return lines;
}

class AnswerSplitter {
public:
    explicit AnswerSplitter(std::string_view answer)
        : lines_(linesOf(answer)) {}

    [[nodiscard]] std::vector<AnswerBlock> run() {
        while (at_ < lines_.size()) {
            if (!takeUnavailable() && !takeSuggestion()) {
                text_ += std::string(lines_[at_++]) + '\n';
            }
        }
        closeText();
        return std::move(blocks_);
    }

private:
    [[nodiscard]] bool takeUnavailable() {
        if (trimmed(lines_[at_]) != unavailableHeading) {
            return false;
        }
        AnswerBlock block{AnswerBlockKind::Unavailable, {}};
        std::size_t next = at_ + 1;
        for (; next < lines_.size() && lines_[next].starts_with(listMark); ++next) {
            block.items.emplace_back(trimmed(lines_[next].substr(listMark.size())));
        }
        if (block.items.empty()) {
            return false; // nothing is named, so the line stays text
        }
        add(std::move(block), next);
        return true;
    }

    [[nodiscard]] bool takeSuggestion() {
        if (!trimmed(lines_[at_]).starts_with(suggestionLabel)) {
            return false;
        }
        std::string text(trimmed(lines_[at_]).substr(suggestionLabel.size()));
        std::size_t next = at_ + 1;
        for (; next < lines_.size() && !trimmed(lines_[next]).empty(); ++next) {
            if (trimmed(lines_[next]).starts_with(suggestionLabel) ||
                trimmed(lines_[next]) == unavailableHeading) {
                break;
            }
            text += '\n' + std::string(lines_[next]);
        }
        text = trimmed(text);
        if (text.empty()) {
            return false;
        }
        add({AnswerBlockKind::Suggestion, std::move(text)}, next);
        return true;
    }

    void add(AnswerBlock block, std::size_t next) {
        closeText();
        blocks_.push_back(std::move(block));
        at_ = next;
    }

    void closeText() {
        if (const std::string_view text = trimmed(text_); !text.empty()) {
            blocks_.push_back({AnswerBlockKind::Text, std::string(text)});
        }
        text_.clear();
    }

    std::vector<std::string_view> lines_;
    std::size_t at_ = 0;
    std::string text_;
    std::vector<AnswerBlock> blocks_;
};

struct Advice {
    std::string_view names;
    std::string_view advice;
};

} // namespace

std::vector<AnswerBlock> splitAnswer(std::string_view answer) {
    return AnswerSplitter(answer).run();
}

std::string_view recordingAdvice(std::string_view missingItem) {
    // In this order: the first text that `missingItem` contains decides.
    constexpr std::array<Advice, 9> table = {{
        {"no Selection, Graph", "Attach Selection or Last run with + and ask again."},
        {"payload", "Publish these values in the event, then record a new run."},
        {"recording was off", "Run again with telemetry recording on, then attach Last run."},
        {"no recorded run", "Run the scene with telemetry recording on, then attach Last run."},
        {"initial state", "Record a new run with telemetry recording on from its start."},
        {"creation record", "Record a new run with telemetry recording on from its start."},
        {"selected", "Record a new run and select the event or finding there."},
        {"is not in the", "Check that it still exists, then attach it again."},
        {" ticks ", "Widen the tick range on the Last run chip, or record a new run."},
    }};
    const auto found = std::find_if(table.begin(), table.end(), [missingItem](const Advice& row) {
        return missingItem.find(row.names) != std::string_view::npos;
    });
    return found != table.end()
               ? found->advice
               : "Record a run that shows this with telemetry recording on, then attach Last run.";
}

} // namespace aegis::assistant
