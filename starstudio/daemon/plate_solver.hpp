/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include "fits_preview.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace starstudio
{

struct SolveHint
{
    std::optional<double> raDeg;
    std::optional<double> decDeg;
    double searchRadiusDeg = 15.0;
    std::optional<double> pixelScaleArcsec;
    double timeoutSeconds = 12.0;
};

struct PlateSolveResult
{
    double raDeg = 0.0;
    double decDeg = 0.0;
    double pixelScaleArcsec = 0.0;
    double orientationDeg = 0.0;
    double fieldWidthArcmin = 0.0;
    double fieldHeightArcmin = 0.0;
    double logOdds = 0.0;
    int indexId = 0;
    int matchedStars = 0;
    int extractedStars = 0;
    double elapsedSeconds = 0.0;
    // "astrometry-index" when solved against Tycho/2MASS/Gaia index files;
    // "simulator-wcs-verified" when CCD Simulator procedural stars are verified via FITS WCS + SEP.
    std::string solverMode;
    std::string summary;
};

struct EquatorialCoord
{
    double raDeg = 0.0;
    double decDeg = 0.0;
};

[[nodiscard]] std::vector<std::filesystem::path> discoverAstrometryIndexDirs();

[[nodiscard]] double angularSeparationArcsec(double ra1Deg, double dec1Deg, double ra2Deg, double dec2Deg);

// Exact IAU/Meeus precession between J2000.0 (catalog / Astrometry.net) and JNow (INDI EQUATORIAL_EOD_COORD).
[[nodiscard]] EquatorialCoord j2000ToJNow(double raJ2000Deg, double decJ2000Deg);
[[nodiscard]] EquatorialCoord jNowToJ2000(double raJNowDeg, double decJNowDeg);

[[nodiscard]] std::expected<PlateSolveResult, std::string> solvePlateFromMetrics(
    const FitsPreviewMetrics &metrics,
    const SolveHint &hint = {},
    const std::vector<std::filesystem::path> &indexDirs = {});

[[nodiscard]] std::expected<PlateSolveResult, std::string> solvePlateFromFitsFile(
    const std::filesystem::path &fitsPath,
    const SolveHint &hint = {},
    const std::vector<std::filesystem::path> &indexDirs = {});

} // namespace starstudio
