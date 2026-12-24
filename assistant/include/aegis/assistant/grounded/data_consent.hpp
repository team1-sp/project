#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/sent_request.hpp"

// What a question would send of one data category, and the same question without it (US-33.4,
// srs.fr.33.24, 33.27 and 33.40). Both work on one assembled context, so the consent dialog lists
// exactly the data that is sent or removed afterwards, even if the project changes meanwhile.
namespace aegis::assistant {

struct CategoryDisclosure {
    std::string category;
    std::vector<DisclosedItem> items;

    [[nodiscard]] std::size_t totalBytes() const noexcept;
};

// Everything in `context` that belongs to `category` (sourceCodeCategory or telemetryCategory),
// including earlier messages that carry it. No items means the question sends none of it.
[[nodiscard]] CategoryDisclosure discloseCategory(const AssembledContext& context,
                                                  std::string_view category);

// `context` without any data of `category` (srs.fr.33.40). Structured evidence loses only the
// fields of the category; an earlier message that carries it is replaced whole by its
// placeholder. The typed question always stays.
[[nodiscard]] AssembledContext withoutCategory(AssembledContext context, std::string_view category);

// Whether free text names a source file or line, so it counts as source code (srs.fr.33.40,
// 33.55): a path in Scripts/, a C, C++, Lua or Python file name, or "line N". It prefers asking
// once too often over sending a name unasked.
[[nodiscard]] bool namesSourceFile(std::string_view text);

// srs.fr.33.50: whether an asset's name and path count as source code. Unlike namesSourceFile(),
// it looks only at the file itself, so "Assets/line 2.png" and "Assets/door.h.png" do not count.
[[nodiscard]] bool isScriptAsset(const AssetFacts& asset);

// srs.fr.33.51, 33.55: an entry logged during a run, which is telemetry as a whole. A tick number
// is telemetry too, so an entry that has one counts.
[[nodiscard]] bool isRunLogEntry(const LogEntryFacts& entry);

// "Run 7, Start and ticks 0-120: events, field writes".
[[nodiscard]] std::string describeRun(const RunEvidence& run);

[[nodiscard]] std::string leftOutPlaceholder(std::string_view category);

} // namespace aegis::assistant
