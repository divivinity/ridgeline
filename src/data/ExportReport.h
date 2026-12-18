#pragma once

#include "ExportMetadata.h"
#include "sim/TerrainModel.h"
#include "sim/Types.h"

#include <string>

// Self-contained HTML planning report. Qt-free so the body can be asserted
// without a display; the File menu writes it through Exporter.
namespace ExportReport {

std::string html(const ExportMetadata& metadata, const FieldGrid& grid,
                 const TerrainModel& terrain);

} // namespace ExportReport
