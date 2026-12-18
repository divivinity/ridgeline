# Export metadata and printable report

Design agreed 2026-12-16. Roadmap item 8 follow-up after Coverage GeoTIFF
(#13) and the still-open metric submenu (#20, not this slice).

## Purpose

A planner handing a coverage PNG, CSV or GeoTIFF to someone else currently
hands over pixels or rows and almost no scenario context. GeoTIFF stamps
`Software = Ridgeline`; CSV and PNG stamp nothing. Receiver criteria, source
list and propagation mode live only in the running app or a `.json` scenario
file that may not travel with the export.

This slice stamps a compact, stable subset of that context into each existing
export, and adds a self-contained HTML planning report for a human handoff.

## Scope

In:

- One canonical `ExportMetadata` captured from the live `SimEngine` at export
  time.
- Embed that metadata in Coverage CSV, Coverage GeoTIFF and Coverage PNG.
- File ▸ Export ▸ Planning Report… writing a standalone HTML document.
- Headless tests for preamble, tags, HTML content and “empty metadata leaves
  today’s file shape”.

Out, deliberately:

- PDF / Qt PrintSupport.
- Embedding the map grab in the HTML (Coverage PNG remains a separate export).
- Sidecar JSON files.
- The GeoTIFF metric submenu in unmerged #20 (desired signal only, as on
  `master`).
- Measured antenna pattern arrays (filename only, when present).
- Auto-opening the report in a browser.
- Snapshotted-at-solve metadata. Export uses the engine as it is now, which
  is the same stale-result situation the rest of the app already surfaces.

## Approaches considered

**A. Canonical `ExportMetadata`, per-format projections (chosen).** One struct;
CSV, GeoTIFF, PNG and HTML each render a view of it. Empty metadata keeps
today’s bytes-of-payload shape, so existing tests that omit metadata stay
valid. The File menu always passes metadata.

**B. One JSON blob stuffed into every format.** Easy round-trip, ugly in
QGIS/Excel, and a measured pattern would bloat a raster.

**C. Independent writers in each exporter.** Fast to hack, then the three
files and the report disagree about keys and rounding.

## Architecture

### ExportMetadata

New Qt-free module, `src/data/ExportMetadata.{h,cpp}`.

Captured from `SimEngine` (and, for location, `TerrainModel`):

| Field | Source | Notes |
| --- | --- | --- |
| `modeLabel` | `SimEngine::mode` | UI names: `Quick preview`, `Balanced`, `High accuracy · ITM` |
| receiver | `SimEngine::receiver` | height AGL, sensitivity dBm, bandwidth Hz, noise figure dB, required SINR dB, fade-margin target dB, polarization |
| sources | `SimEngine::antennas()` | see below |
| `calibrationOffsetDb` | `calibration` | present only when `calibration.enabled` |
| terrain origin / extent | `TerrainModel` | WGS84 when georeferenced; otherwise omitted (local metres are already in CSV columns) |

Each source is labelled **Emitter N** / **Jammer N** with independent
ordinals, matching `ScenarioTree`. Fields: role, label, frequency MHz, power
W, gain dBi, antenna type, AGL height, polarization, optional
`patternSource`, and position: WGS84 lat/lon when `hasGeoPosition` or the
terrain is georeferenced (via `worldToLatLon` on XZ); otherwise world X/Z
metres.

Not included: pattern sample arrays, vegetation polygons, layer stack,
scenario file path, operator name.

`ExportMetadata::fromEngine(const SimEngine&)` is the only builder the UI
uses. Tests may aggregate a struct by hand.

### Human paragraph

`humanDescription()` is one ASCII/UTF-8 paragraph used as GeoTIFF
ImageDescription and PNG `Description`. Shape:

```
Ridgeline coverage · High accuracy · ITM. Receiver −100 dBm, required SINR 10 dB, fade margin 10 dB, 1.5 m AGL, vertical. Sources: Emitter 1 150 MHz 50 W at 35.595100°,-82.551500°; Jammer 1 150 MHz 10 W at …
```

Keep it one line. No HTML. No control characters.

### CSV

When metadata is non-empty, write `# ` comment lines, then the existing
header and rows. Comment lines, in order:

```
# Ridgeline coverage export
# mode: High accuracy · ITM
# receiver_height_agl_m: 1.5
# sensitivity_dbm: -100
# bandwidth_hz: 25000
# noise_figure_db: 5
# required_sinr_db: 10
# fade_margin_target_db: 10
# polarization: vertical
# calibration_offset_db: 1.2          (omitted if calibration is off)
# source: Emitter 1,emitter,150 MHz,50 W,3.0 dBi,omni,10.0 m AGL,35.59510000,-82.55150000
```

A local-metre source uses `x_m=` / `z_m=` instead of lat/lon. `pattern=` is
appended when `patternSource` is non-empty.

Empty metadata: first line remains the column header (existing tests).

Numbers use `std::locale::classic()`, same as the data rows. Comment text
must not contain newlines; replace them with spaces if a user string has
them.

### GeoTIFF

Pixel placement, no-data, band description (`Desired signal`) and unit
(`dBm`) are unchanged.

When metadata is non-empty, additionally:

- TIFF tag 270 ImageDescription = `humanDescription()` (NUL-terminated
  ASCII, overflow like other long tags). Inserted in ascending tag order,
  before Software (305).
- Extra GDALMetadata items, alongside the existing DESCRIPTION/UNITTYPE:

  | name | value |
  | --- | --- |
  | `RIDGELINE_MODE` | mode label |
  | `RIDGELINE_SENSITIVITY_DBM` | receiver sensitivity |
  | `RIDGELINE_REQUIRED_SINR_DB` | required SINR |
  | `RIDGELINE_FADE_MARGIN_TARGET_DB` | fade-margin target |
  | `RIDGELINE_SOURCE_COUNT` | decimal count |

Default-constructed `ExportMetadata` is empty (`modeLabel` empty, no sources):
exporters then write today’s file shape. `fromEngine` always fills `modeLabel`.
`CoverageGeoTiff::encode` and the `Exporter` methods take `const ExportMetadata&`
with that default.

### PNG

`QImage::setText("Software", "Ridgeline")` and
`setText("Description", humanDescription())` on the image passed to
`savePng`, when metadata is non-empty. Qt’s PNG writer stores these as tEXt.
Pixels are unchanged. Viewport grab still goes through `savePng` after
`toImage()`.

The false-colour `exportPng(grid, path)` helper is not on the File menu; if
it is called without metadata it stays as today.

### Planning report (HTML)

New Qt-free `src/data/ExportReport.{h,cpp}`.

```
std::string html(const ExportMetadata&, const FieldGrid&, const TerrainModel&);
bool write(const std::string& path, ...);  // atomic QSaveFile, or ofstream + same pattern as CSV
```

Prefer the same atomic write helper as other exporters (Qt `QSaveFile` in
`Exporter::exportReport`, HTML body from `ExportReport::html`).

Document:

- `<!DOCTYPE html>`, UTF-8, no external CSS/JS.
- Title `Ridgeline planning report`.
- Generated timestamp in UTC, `YYYY-MM-DD HH:MM UTC`.
- Sections: Location (when georeferenced), Mode, Receiver, Sources, Coverage
  summary.
- Coverage summary from the **current** `FieldGrid`: in-service count, out
  of service count, percentage in service, min/max finite desired dBm.
  Empty/invalid grid is not a report (same “Run Solve first” guard as the
  other exports).
- Light print stylesheet (`@media print` and a readable on-screen light
  page). This is a handoff document, not the dark workspace.
- Every operator-controlled string (antenna type, polarization,
  patternSource, labels) HTML-escaped (`&`, `<`, `>`, `"`).

Menu: File ▸ Export ▸ Planning Report…, object name `ExportReportAction`.
Does not auto-open a browser. Status line on success; critical dialog on
write failure.

## File / API changes

| File | Change |
| --- | --- |
| `src/data/ExportMetadata.h/.cpp` | struct, `fromEngine`, `humanDescription`, CSV comment lines, GDAL extra items |
| `src/data/ExportReport.h/.cpp` | `html()` |
| `src/data/CoverageGeoTiff.h/.cpp` | optional metadata on `encode` |
| `src/data/Exporter.h/.cpp` | optional metadata on CSV/GeoTIFF/`savePng`; `exportReport` |
| `src/ui/MainWindow.cpp` | pass metadata on existing exports; new action |
| `tests/test_ui_interactions.cpp` | CSV/PNG/GeoTIFF embed + empty-metadata regression |
| `tests/test_export_report.cpp` or the same suite | HTML escape + service counts |
| `README.md` | Export section: comments, tags, Planning Report |
| `docs/ROADMAP.md` | not edited (open #19 already rewrites it) |

`RIDGELINE_PHYSICS_TEST_SOURCES` does not need these files unless a physics
suite calls them. Wire `ExportMetadata`/`ExportReport`/`CoverageGeoTiff` into
the suite that already tests `Exporter` (`test_ui_interactions.cpp`).

## Tests

Without metadata:

- Existing CSV first-line header, GeoTIFF placement, PNG pixel tests still
  pass.

With a fixture of two emitters / one jammer, Engineering mode, georeferenced
terrain, calibration off:

- CSV starts with `# Ridgeline coverage export` and `# mode: High accuracy · ITM`,
  contains one `# source:` line per antenna, then the original header.
- GeoTIFF still places cells as today; file bytes contain the ImageDescription
  paragraph and `RIDGELINE_MODE`.
- PNG reloaded with `QImage` has `text("Description")` equal to
  `humanDescription()` and the same pixels as a metadata-less save of the
  same image.
- HTML contains escaped `&lt;` when antenna type is `omni <test>`, contains
  `High accuracy · ITM`, each source label, receiver sensitivity, and
  in-service counts matching the fixture grid.
- `fromEngine` round-trip: mode label and source ordinals match ScenarioTree
  numbering (two jammers → Jammer 1, Jammer 2).

Write failure: directory path, same as CSV, returns false and leaves an
existing report file untouched.

No MainWindow GUI test required for this slice unless a one-liner already
exists for GeoTIFF export; do not add a display-bound test only to prove the
menu text.

## Risks

- **CSV comments vs Excel.** Excel shows `#` lines as extra rows. That is
  accepted: the alternative (sidecar) was rejected, and QGIS delimited-text
  can skip comment lines.
- **TIFF tag order.** ImageDescription (270) must sit between Photometric
  (262) and Software (305) in the directory. A misplaced tag is an invalid
  GeoTIFF; the existing RasterTiff decode in tests will catch a broken
  directory.
- **Stale results.** Metadata is live; the raster is the last solve. Same as
  editing a source after Solve today. Not solved here.
- **GDAL metadata XML size.** Extra items are short keys, not a source JSON
  blob, so the overflow region stays small.

## Done when

- File ▸ Export PNG, CSV and GeoTIFF after a solve carry the compact
  metadata; Planning Report writes HTML a browser can print.
- Empty-metadata exporters match today’s tests.
- README documents the comments, GDAL keys and the new menu item.
