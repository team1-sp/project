#pragma once

#include "engine/telemetry/recording.hpp"

namespace engine::telemetry {

// Where a TelemetryRecorder writes its records while the run goes on, such as the recording file
// (US-8.2, US-8.3). The recorder calls it, and not the other way round, so that the time of writing
// is part of the measured tick (srs.fr.8.25).
class IRecordingWriter {
public:
    virtual ~IRecordingWriter() = default;

    // Writes what `recording` got since the last call. Called at the end of every completed tick
    // (srs.fr.8.28, step 5) and once more when the run ends. The times of a tick are known only
    // after its write, so the sample of the tick that is just ending, whose tick is
    // recording.totals().ticks, still lacks tickMilliseconds and telemetryMilliseconds: write that
    // sample with the next call. In the last call every sample is complete.
    virtual void writeRecords(const TelemetryRecording& recording) = 0;
    // Writes the closing summary, after the last writeRecords(), whose time it holds.
    virtual void writeSummary(const RecordingSummary& summary) = 0;
};

} // namespace engine::telemetry
