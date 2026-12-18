#include "ExportReport.h"

#include <cmath>
#include <ctime>
#include <iomanip>
#include <locale>
#include <sstream>

namespace {

std::string escape(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c; break;
        }
    }
    return out;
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

// Same power rule as ExportMetadata.cpp: one decimal place would publish
// 0.01 W and 0.001 W as zero.
std::string formatPowerW(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    if (std::isfinite(value) && std::fabs(value - std::round(value)) < 1e-4)
        out << static_cast<long long>(std::round(value));
    else
        out << std::defaultfloat << std::setprecision(6) << value;
    return out.str();
}

std::string formatLatLon(double value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(6) << value;
    return out.str();
}

std::string utcNow() {
    std::time_t now = std::time(nullptr);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::put_time(&utc, "%Y-%m-%d %H:%M UTC");
    return out.str();
}

void cell(std::ostringstream& html, const std::string& text) {
    html << "<td>" << escape(text) << "</td>";
}

} // namespace

namespace ExportReport {

std::string html(const ExportMetadata& metadata, const FieldGrid& grid,
                 const TerrainModel& terrain) {
    std::size_t inService = 0;
    std::size_t counted = 0;
    float minDbm = 0.0f;
    float maxDbm = 0.0f;
    bool haveDbm = false;
    const std::size_t cells = grid.cellCount();
    for (std::size_t i = 0; i < cells; ++i) {
        ++counted;
        if (i < grid.service.size() && grid.service[i]) ++inService;
        if (i < grid.dbm.size() && std::isfinite(grid.dbm[i])) {
            if (!haveDbm) {
                minDbm = maxDbm = grid.dbm[i];
                haveDbm = true;
            } else {
                minDbm = std::min(minDbm, grid.dbm[i]);
                maxDbm = std::max(maxDbm, grid.dbm[i]);
            }
        }
    }
    const std::size_t outService = counted > inService ? counted - inService : 0;
    const double percent = counted == 0 ? 0.0 : (100.0 * static_cast<double>(inService) /
                                                 static_cast<double>(counted));

    std::ostringstream html;
    html.imbue(std::locale::classic());
    html <<
        "<!DOCTYPE html>\n"
        "<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
        "<title>Ridgeline planning report</title>\n"
        "<style>\n"
        "body{font:15px/1.45 system-ui,Segoe UI,sans-serif;color:#1a2332;"
        "background:#f6f7f9;margin:0;padding:32px;}\n"
        "main{max-width:52rem;margin:0 auto;background:#fff;padding:28px 32px;"
        "border:1px solid #d5dbe3;border-radius:8px;}\n"
        "h1{font-size:1.45rem;margin:0 0 .25rem;}\n"
        "h2{font-size:1.05rem;margin:1.6rem 0 .5rem;border-bottom:1px solid #e4e9ef;"
        "padding-bottom:.3rem;}\n"
        ".meta{color:#5b6778;margin:0 0 1.2rem;}\n"
        "table{border-collapse:collapse;width:100%;}\n"
        "th,td{text-align:left;padding:.35rem .5rem;border-bottom:1px solid #e8edf3;"
        "vertical-align:top;}\n"
        "th{color:#5b6778;font-weight:600;font-size:.85rem;}\n"
        "@media print{body{background:#fff;padding:0;}main{border:0;}}\n"
        "</style></head><body><main>\n"
        "<h1>Ridgeline planning report</h1>\n"
        "<p class=\"meta\">Generated " << escape(utcNow()) << "</p>\n";

    html << "<h2>Mode</h2>\n<p>" << escape(metadata.modeLabel) << "</p>\n";

    if (metadata.georeferenced || terrain.hasGeoReference()) {
        html << "<h2>Location</h2>\n<p>";
        if (metadata.georeferenced) {
            html << "SW " << escape(formatLatLon(metadata.originLatDeg)) << "°, "
                 << escape(formatLatLon(metadata.originLonDeg)) << "° · NE "
                 << escape(formatLatLon(metadata.northLatDeg)) << "°, "
                 << escape(formatLatLon(metadata.eastLonDeg)) << "°";
        } else {
            html << "Local metres (no WGS84 placement)";
        }
        html << "</p>\n";
    }

    html << "<h2>Receiver</h2>\n<table><tbody>\n";
    auto row = [&](const char* name, const std::string& value) {
        html << "<tr><th>" << name << "</th>";
        cell(html, value);
        html << "</tr>\n";
    };
    row("Height AGL", formatScalar(metadata.receiver.receiverHeightAglM) + " m");
    row("Sensitivity", formatScalar(metadata.receiver.sensitivityDbm) + " dBm");
    row("Bandwidth", formatScalar(metadata.receiver.bandwidthHz) + " Hz");
    row("Noise figure", formatScalar(metadata.receiver.noiseFigureDb) + " dB");
    row("Required SINR", formatScalar(metadata.receiver.requiredSnrDb) + " dB");
    row("Fade-margin target", formatScalar(metadata.receiver.fadeMarginTargetDb) + " dB");
    row("Polarization", metadata.receiver.polarization);
    if (metadata.calibrationEnabled)
        row("Calibration offset", formatScalar(metadata.calibrationOffsetDb) + " dB");
    html << "</tbody></table>\n";

    html << "<h2>Sources</h2>\n";
    if (metadata.sources.empty()) {
        html << "<p>None.</p>\n";
    } else {
        html << "<table><thead><tr>"
                "<th>Source</th><th>Role</th><th>Frequency</th><th>Power</th>"
                "<th>Gain</th><th>Type</th><th>AGL</th><th>Position</th>"
                "</tr></thead><tbody>\n";
        for (const ExportSource& source : metadata.sources) {
            html << "<tr>";
            cell(html, source.label);
            cell(html, source.jammer ? "jammer" : "emitter");
            cell(html, formatScalar(source.frequencyMHz) + " MHz");
            cell(html, formatPowerW(source.powerW) + " W");
            cell(html, formatScalar(source.gainDbi) + " dBi");
            cell(html, source.antennaType);
            cell(html, formatScalar(source.heightAglM) + " m");
            std::string position;
            if (source.hasLatLon)
                position = formatLatLon(source.latitudeDeg) + "°, " +
                           formatLatLon(source.longitudeDeg) + "°";
            else
                position = "x " + formatScalar(source.worldX) + " m, z " +
                           formatScalar(source.worldZ) + " m";
            if (!source.patternSource.empty())
                position += " · " + source.patternSource;
            cell(html, position);
            html << "</tr>\n";
        }
        html << "</tbody></table>\n";
    }

    html << "<h2>Coverage summary</h2>\n<table><tbody>\n";
    row("In service", std::to_string(inService) + " of " + std::to_string(counted) +
                          " cells (" + formatScalar(percent) + "%)");
    row("Out of service", std::to_string(outService) + " cells");
    if (haveDbm) {
        row("Desired signal", formatScalar(minDbm) + " to " + formatScalar(maxDbm) + " dBm");
    } else {
        row("Desired signal", "no finite cells");
    }
    html << "</tbody></table>\n</main></body></html>\n";
    return html.str();
}

} // namespace ExportReport
