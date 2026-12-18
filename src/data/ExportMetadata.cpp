#include "ExportMetadata.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace {

std::string sanitizeLine(std::string text) {
    for (char& c : text) {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    return text;
}

std::string formatScalar(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    if (std::isfinite(value) && std::fabs(value - std::round(value)) < 1e-4)
        out << static_cast<long long>(std::round(value));
    else
        out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

// One decimal place prints a real 0.01 W or 0.001 W transmitter as 0.0 W.
// Six significant digits covers the source control and still prints a whole
// number of watts as an integer. ExportReport.cpp keeps the same rule.
std::string formatPowerW(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    if (std::isfinite(value) && std::fabs(value - std::round(value)) < 1e-4)
        out << static_cast<long long>(std::round(value));
    else
        out << std::defaultfloat << std::setprecision(6) << value;
    return out.str();
}

// heightAglM is authoritative only for a source with a geographic position.
// On local terrain a height edit updates position.y and leaves that field at
// its default, so the exported height has to come from the world elevation.
float exportedHeightAglM(const Antenna& antenna, const TerrainModel& terrain) {
    if (antenna.hasGeoPosition)
        return antenna.heightAglM;
    const float ground = terrain.heightAtWorld(antenna.position.x, antenna.position.z);
    return std::max(0.0f, antenna.position.y - ground);
}

std::string formatLatLon(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(8) << value;
    return out.str();
}

std::string formatLatLonShort(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(6) << value;
    return out.str();
}

std::string formatMetres(float value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(3) << value;
    return out.str();
}

std::string sourcePosition(const ExportSource& source) {
    if (source.hasLatLon)
        return formatLatLon(source.latitudeDeg) + "," + formatLatLon(source.longitudeDeg);
    return "x_m=" + formatMetres(source.worldX) + ",z_m=" + formatMetres(source.worldZ);
}

std::string sourcePositionHuman(const ExportSource& source) {
    if (source.hasLatLon)
        return formatLatLonShort(source.latitudeDeg) + "°," +
               formatLatLonShort(source.longitudeDeg) + "°";
    return "x " + formatMetres(source.worldX) + " m, z " + formatMetres(source.worldZ) + " m";
}

} // namespace

std::string ExportMetadata::labelForMode(SimEngine::Mode mode) {
    if (mode == SimEngine::Mode::Preview) return "Quick preview";
    if (mode == SimEngine::Mode::Engineering) return "High accuracy · ITM";
    return "Balanced";
}

ExportMetadata ExportMetadata::capture(SimEngine::Mode mode,
                                       const ReceiverSettings& receiver,
                                       const std::vector<Antenna>& antennas,
                                       const TerrainModel& terrain,
                                       const CoverageCalibrationSettings& calibration) {
    ExportMetadata meta;
    meta.modeLabel = labelForMode(mode);
    meta.receiver = receiver;
    meta.calibrationEnabled = calibration.enabled;
    meta.calibrationOffsetDb = calibration.desiredPowerOffsetDb;
    meta.georeferenced = terrain.hasGeoReference();
    if (meta.georeferenced) {
        meta.originLatDeg = terrain.originLatDeg;
        meta.originLonDeg = terrain.originLonDeg;
        const glm::vec3 extent = terrain.worldSize();
        const auto ne = terrain.worldToLatLon(extent.x, extent.z);
        meta.northLatDeg = ne.latDeg;
        meta.eastLonDeg = ne.lonDeg;
    }

    int emitterOrdinal = 1;
    int jammerOrdinal = 1;
    meta.sources.reserve(antennas.size());
    for (const Antenna& antenna : antennas) {
        ExportSource source;
        source.jammer = antenna.isJammer;
        source.label = antenna.isJammer
            ? "Jammer " + std::to_string(jammerOrdinal++)
            : "Emitter " + std::to_string(emitterOrdinal++);
        source.frequencyMHz = antenna.frequencyMHz;
        source.powerW = antenna.powerW;
        source.gainDbi = antenna.gainDbi;
        source.antennaType = sanitizeLine(antenna.antennaType);
        source.polarization = sanitizeLine(antenna.polarization);
        source.patternSource = sanitizeLine(antenna.patternSource);
        source.worldX = antenna.position.x;
        source.worldZ = antenna.position.z;
        source.heightAglM = exportedHeightAglM(antenna, terrain);
        if (antenna.hasGeoPosition) {
            source.hasLatLon = true;
            source.latitudeDeg = antenna.latitudeDeg;
            source.longitudeDeg = antenna.longitudeDeg;
        } else if (terrain.hasGeoReference()) {
            const auto ll = terrain.worldToLatLon(antenna.position.x, antenna.position.z);
            source.hasLatLon = true;
            source.latitudeDeg = ll.latDeg;
            source.longitudeDeg = ll.lonDeg;
        }
        meta.sources.push_back(std::move(source));
    }
    return meta;
}

std::string ExportMetadata::humanDescription() const {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "Ridgeline coverage · " << modeLabel << ". Receiver "
        << formatScalar(receiver.sensitivityDbm) << " dBm, required SINR "
        << formatScalar(receiver.requiredSnrDb) << " dB, fade margin "
        << formatScalar(receiver.fadeMarginTargetDb) << " dB, "
        << formatScalar(receiver.receiverHeightAglM) << " m AGL, "
        << sanitizeLine(receiver.polarization) << ". Sources:";
    if (sources.empty()) {
        out << " none";
        return out.str();
    }
    for (std::size_t i = 0; i < sources.size(); ++i) {
        const ExportSource& source = sources[i];
        out << (i == 0 ? " " : "; ") << source.label << " "
            << formatScalar(source.frequencyMHz) << " MHz "
            << formatPowerW(source.powerW) << " W at "
            << sourcePositionHuman(source);
    }
    return out.str();
}

std::vector<std::string> ExportMetadata::csvCommentLines() const {
    if (empty()) return {};
    std::vector<std::string> lines;
    lines.push_back("# Ridgeline coverage export");
    lines.push_back("# mode: " + sanitizeLine(modeLabel));
    lines.push_back("# receiver_height_agl_m: " + formatScalar(receiver.receiverHeightAglM));
    lines.push_back("# sensitivity_dbm: " + formatScalar(receiver.sensitivityDbm));
    lines.push_back("# bandwidth_hz: " + formatScalar(receiver.bandwidthHz));
    lines.push_back("# noise_figure_db: " + formatScalar(receiver.noiseFigureDb));
    lines.push_back("# required_sinr_db: " + formatScalar(receiver.requiredSnrDb));
    lines.push_back("# fade_margin_target_db: " + formatScalar(receiver.fadeMarginTargetDb));
    lines.push_back("# polarization: " + sanitizeLine(receiver.polarization));
    if (calibrationEnabled)
        lines.push_back("# calibration_offset_db: " + formatScalar(calibrationOffsetDb));
    for (const ExportSource& source : sources) {
        std::ostringstream line;
        line.imbue(std::locale::classic());
        line << "# source: " << source.label << ','
             << (source.jammer ? "jammer" : "emitter") << ','
             << formatScalar(source.frequencyMHz) << " MHz,"
             << formatPowerW(source.powerW) << " W,"
             << std::fixed << std::setprecision(1) << source.gainDbi << " dBi,"
             << source.antennaType << ','
             << std::fixed << std::setprecision(1) << source.heightAglM << " m AGL,"
             << sourcePosition(source);
        if (!source.patternSource.empty())
            line << ",pattern=" << source.patternSource;
        lines.push_back(line.str());
    }
    return lines;
}

std::vector<std::pair<std::string, std::string>> ExportMetadata::gdalItems() const {
    if (empty()) return {};
    return {
        {"RIDGELINE_MODE", modeLabel},
        {"RIDGELINE_SENSITIVITY_DBM", formatScalar(receiver.sensitivityDbm)},
        {"RIDGELINE_REQUIRED_SINR_DB", formatScalar(receiver.requiredSnrDb)},
        {"RIDGELINE_FADE_MARGIN_TARGET_DB", formatScalar(receiver.fadeMarginTargetDb)},
        {"RIDGELINE_SOURCE_COUNT", std::to_string(sources.size())},
    };
}
