#pragma once
#include <string>
#include "ExportMetadata.h"
#include "sim/Types.h"
#include "sim/TerrainModel.h"
#include "data/CoverageGeoTiff.h"
class QImage;

// Static image/grid export helpers. Return false on invalid input or write failure.
class Exporter {
public:
    // Atomic PNG replacement; null images and failed writes preserve the target.
    // Non-empty metadata is stored as PNG tEXt Software/Description.
    static bool savePng(const QImage& image, const std::string& path,
                        const ExportMetadata& metadata = {});
    // Write a false-color PNG: strong signal (high dBm) = green,
    // medium = yellow, weak = red. NaN cells = transparent black.
    // Requires Qt (QImage).
    static bool exportPng(const FieldGrid& grid, const std::string& path);

    // Write coordinates and RF metrics, with a header and one row per cell.
    // NaN cells are written as the literal string "nan". Non-empty metadata
    // is a `# ` comment preamble above the header.
    static bool exportCsv(const FieldGrid& grid, const std::string& path);
    static bool exportCsv(const FieldGrid& grid, const TerrainModel& terrain,
                          const std::string& path,
                          const ExportMetadata& metadata = {});
    // Atomic single-metric GeoTIFF (see CoverageGeoTiff). Fails, leaving the
    // target untouched, when the terrain has no real-world location.
    // Non-empty metadata is ImageDescription plus extra GDAL keys.
    static bool exportGeoTiff(const FieldGrid& grid, const TerrainModel& terrain,
                              const std::string& path,
                              CoverageGeoTiff::Metric metric =
                                  CoverageGeoTiff::Metric::DesiredSignal,
                              const ExportMetadata& metadata = {});
    // Self-contained HTML planning report. Same "grid must be valid" rule as
    // the other coverage exports.
    static bool exportReport(const FieldGrid& grid, const TerrainModel& terrain,
                             const ExportMetadata& metadata,
                             const std::string& path);
};
