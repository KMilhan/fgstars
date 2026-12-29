/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace starstudio
{

struct ExtractedStar
{
    double x = 0.0;
    double y = 0.0;
    double flux = 0.0;
    double hfrPx = 0.0;
};

struct DriftMeasurement
{
    bool valid = false;
    int matchedStars = 0;
    double dxPx = 0.0;
    double dyPx = 0.0;
    double totalPx = 0.0;
    double totalArcsec = 0.0;
};

struct FitsPreviewMetrics
{
    int width = 0;
    int height = 0;
    int channels = 1;
    int previewWidth = 0;
    int previewHeight = 0;
    double exposureSeconds = 0.0;
    double sensorTempC = 0.0;
    bool hasSensorTemp = false;
    int gain = 0;
    bool hasGain = false;
    double medianAdu = 0.0;
    double madAdu = 0.0;
    int detectedStars = 0;
    double estimatedHfrPx = 0.0;
    bool hasRaDecHint = false;
    double raHintDeg = 0.0;
    double decHintDeg = 0.0;
    double pixelScaleHintArcsec = 0.0;
    std::string objectName;
    std::string instrumentName;
    std::vector<ExtractedStar> stars;
};

[[nodiscard]] std::expected<FitsPreviewMetrics, std::string> renderFitsBufferToPng(
    std::span<const uint8_t> fitsBytes,
    const std::filesystem::path &outputPngPath,
    int maxPreviewDimension = 1600);

[[nodiscard]] std::expected<FitsPreviewMetrics, std::string> renderFitsFileToPng(
    const std::filesystem::path &fitsPath,
    const std::filesystem::path &outputPngPath,
    int maxPreviewDimension = 1600);

[[nodiscard]] std::expected<FitsPreviewMetrics, std::string> inspectFitsFile(
    const std::filesystem::path &fitsPath);

[[nodiscard]] DriftMeasurement measureStarCentroidDrift(
    std::span<const ExtractedStar> referenceStars,
    std::span<const ExtractedStar> currentStars,
    double pixelScaleArcsec = 1.2);

} // namespace starstudio
