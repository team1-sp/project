#include "engine/headless/run_report.hpp"

#include <nlohmann/json.hpp>

namespace engine::headless {

const char* runInputName(RunInput input) {
    switch (input) {
    case RunInput::None:
        return "None";
    case RunInput::Recording:
        return "Recording";
    case RunInput::Agent:
        return "Agent";
    }
    return "Unknown";
}

double RunReport::ticksPerSecond() const {
    return wallClockSeconds > 0.0 ? static_cast<double>(ticksExecuted) / wallClockSeconds : 0.0;
}

std::string runReportText(const RunReport& report) {
    using Json = nlohmann::ordered_json;
    Json settings{
        {"scene", report.settings.scene},
        {"inputSource", runInputName(report.settings.input)},
    };
    if (report.settings.input == RunInput::Recording) {
        settings["inputRecording"] = report.settings.inputRecording;
    }
    if (report.settings.input == RunInput::Agent) {
        settings["agentStrategy"] = report.settings.agentStrategy;
    }
    settings["seed"] = report.settings.seed;
    settings["maxTicks"] = report.settings.maxTicks;
    settings["stopOnObjective"] = report.settings.stopOnObjective;
    settings["stopOnFailure"] = report.settings.stopOnFailure;
    settings["recordTelemetry"] = report.settings.recordTelemetry;

    Json json{
        {"format", "aegis-run-report"},
        {"version", runReportFormatVersion},
        {"run", report.runNumber},
        {"startedAt", report.startedAt},
        {"outcome", runOutcomeName(report.outcome)},
        {"secondaryOutcomes", Json::array()},
    };
    for (const RunOutcome outcome : report.secondaryOutcomes) {
        json["secondaryOutcomes"].push_back(runOutcomeName(outcome));
    }
    if (!report.error.empty()) {
        json["error"] = Json{{"message", report.error}};
        json["error"]["tick"] = report.errorTick ? Json(*report.errorTick) : Json(nullptr);
    }
    const std::optional<Tick> last = lastTickNumber(report.ticksExecuted);
    json["ticksExecuted"] = report.ticksExecuted;
    json["lastTick"] = last ? Json(*last) : Json(nullptr); // srs.fr.1.20
    json["wallClockSeconds"] = report.wallClockSeconds;
    json["ticksPerSecond"] = report.ticksPerSecond();
    json["reachedObjectives"] = Json::array();
    for (const EntityId objective : report.reachedObjectives) {
        json["reachedObjectives"].push_back(static_cast<std::uint64_t>(objective));
    }
    json["warnings"] = report.warnings;
    json["notes"] = report.notes;
    // No bug class is checked yet (US-9.2), which an empty list of bugs alone would hide.
    json["checkedBugClasses"] = Json::array();
    json["bugs"] = Json::array();
    json["settings"] = std::move(settings);
    // An error message can hold any bytes; those that are not UTF-8 are replaced.
    return json.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
}

} // namespace engine::headless
