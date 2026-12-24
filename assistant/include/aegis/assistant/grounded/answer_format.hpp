#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/diagnosis.hpp"

namespace aegis::assistant {

inline constexpr std::string_view groundedContextMagic = "AEGIS_GROUNDED_CONTEXT 1";
inline constexpr std::string_view hypothesisLabel =
    "Hypothesis (not established by the evidence): ";
inline constexpr std::string_view unavailableHeading = "Information not available:";
// Starts a paragraph with a design suggestion (srs.fr.33.18).
inline constexpr std::string_view suggestionLabel = "Suggestion:";

// The evidence-based part of an answer: findings, debug-flag assessments, what is missing and
// labelled hypotheses. Citations travel separately as typed values (diagnosisCitations()).
[[nodiscard]] std::string formatDiagnosis(const Diagnosis& diagnosis);

// srs.fr.33.27: "Note: telemetry was not sent, so this answer may be limited." and a blank line,
// or nothing when no category was withheld.
[[nodiscard]] std::string withheldDataNote(const std::vector<std::string>& withheldCategories);

// Every citation of the diagnosis, in order of first use, without duplicates.
[[nodiscard]] std::vector<GroundedCitation> diagnosisCitations(const Diagnosis& diagnosis);

// The exact text `evidence` adds to the request document (srs.fr.33.39).
[[nodiscard]] std::string renderEvidence(const EvidenceSet& evidence);

// The versioned grounded-context document sent to the AI service. It contains only the assembled
// context (question, permitted history, retrieved evidence) and the deterministic diagnosis.
[[nodiscard]] std::string renderContextDocument(const AssembledContext& context,
                                                const Diagnosis& diagnosis);

} // namespace aegis::assistant
