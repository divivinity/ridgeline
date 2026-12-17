#pragma once

#include "sim/SimEngine.h"

#include <string>
#include <utility>
#include <vector>

// Compact scenario context stamped into PNG/CSV/GeoTIFF exports and the
// planning report. Default-constructed is empty: exporters then write today's
// file shape. fromEngine always fills modeLabel.
struct ExportSource {
    bool jammer = false;
    std::string label;
    float frequencyMHz = 0.0f;
    float powerW = 0.0f;
    float gainDbi = 0.0f;
    std::string antennaType;
    float heightAglM = 0.0f;
    std::string polarization;
    std::string patternSource;
    bool hasLatLon = false;
    double latitudeDeg = 0.0;
    double longitudeDeg = 0.0;
    float worldX = 0.0f;
    float worldZ = 0.0f;
};

struct ExportMetadata {
    std::string modeLabel;
    ReceiverSettings receiver;
    std::vector<ExportSource> sources;
    bool calibrationEnabled = false;
    float calibrationOffsetDb = 0.0f;
    bool georeferenced = false;
    double originLatDeg = 0.0;
    double originLonDeg = 0.0;
    double northLatDeg = 0.0;
    double eastLonDeg = 0.0;

    bool empty() const { return modeLabel.empty() && sources.empty(); }

    static std::string labelForMode(SimEngine::Mode mode);
    static ExportMetadata capture(SimEngine::Mode mode,
                                  const ReceiverSettings& receiver,
                                  const std::vector<Antenna>& antennas,
                                  const TerrainModel& terrain,
                                  const CoverageCalibrationSettings& calibration);

    static ExportMetadata fromEngine(const SimEngine& engine) {
        return capture(engine.mode, engine.receiver, engine.antennas(),
                       engine.terrain(), engine.calibration);
    }

    std::string humanDescription() const;
    std::vector<std::string> csvCommentLines() const;
    std::vector<std::pair<std::string, std::string>> gdalItems() const;
};
