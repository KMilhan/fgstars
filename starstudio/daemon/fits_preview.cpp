/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "fits_preview.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fitsio.h>
#include <format>
#include <fstream>
#include <vector>
#include <zlib.h>

namespace starstudio
{
namespace
{
struct FitsGuard
{
    fitsfile *ptr = nullptr;
    ~FitsGuard()
    {
        if (ptr)
        {
            int status = 0;
            fits_close_file(ptr, &status);
        }
    }
};

std::string fitsErrorString(int status)
{
    char text[FLEN_STATUS]{};
    fits_get_errstatus(status, text);
    return std::format("CFITSIO error {}: {}", status, text);
}

double mtf(double midtone, double x)
{
    if (x <= 0.0)
        return 0.0;
    if (x >= 1.0)
        return 1.0;
    const double denom = (2.0 * midtone - 1.0) * x - midtone;
    if (std::abs(denom) < 1e-12)
        return x;
    return ((midtone - 1.0) * x) / denom;
}

double computeMidtoneForTarget(double normalizedMedian, double targetBg = 0.20)
{
    if (normalizedMedian <= 1e-6)
        return 0.005;
    if (normalizedMedian >= 0.999)
        return 0.5;
    const double m = (normalizedMedian * (targetBg - 1.0)) /
                     (((2.0 * targetBg - 1.0) * normalizedMedian) - targetBg);
    return std::clamp(m, 0.0005, 0.9995);
}

struct ChannelStats
{
    double median = 0.0;
    double mad = 0.0;
    double minVal = 0.0;
    double maxVal = 1.0;
};

ChannelStats computeChannelStats(std::span<const float> plane)
{
    ChannelStats stats;
    if (plane.empty())
        return stats;

    const size_t stride = std::max<size_t>(1, plane.size() / 65536);
    std::vector<float> sample;
    sample.reserve((plane.size() / stride) + 1);
    float mn = plane[0];
    float mx = plane[0];
    for (size_t i = 0; i < plane.size(); i += stride)
    {
        const float v = plane[i];
        if (!std::isfinite(v))
            continue;
        mn = std::min(mn, v);
        mx = std::max(mx, v);
        sample.push_back(v);
    }
    if (sample.empty())
        return stats;

    const size_t mid = sample.size() / 2;
    std::nth_element(sample.begin(), sample.begin() + static_cast<ptrdiff_t>(mid), sample.end());
    const float med = sample[mid];

    std::vector<float> devs;
    devs.reserve(sample.size());
    for (const float v : sample)
        devs.push_back(std::abs(v - med));
    std::nth_element(devs.begin(), devs.begin() + static_cast<ptrdiff_t>(mid), devs.end());

    stats.median = med;
    stats.mad = devs[mid];
    stats.minVal = mn;
    stats.maxVal = mx > mn ? mx : mn + 1.0;
    return stats;
}

struct StarMetrics
{
    int count = 0;
    double meanHfrPx = 0.0;
};

StarMetrics estimateStarMetrics(std::span<const float> plane, int width, int height, const ChannelStats &stats)
{
    StarMetrics metrics;
    if (width < 12 || height < 12)
        return metrics;

    const double sigma = std::max(stats.mad * 1.4826, (stats.maxVal - stats.minVal) * 0.002);
    const float threshold = static_cast<float>(stats.median + 6.0 * sigma);
    double radiusSum = 0.0;

    for (int y = 4; y < height - 4; ++y)
    {
        for (int x = 4; x < width - 4; ++x)
        {
            const float center = plane[static_cast<size_t>(y) * width + x];
            if (center <= threshold)
                continue;

            bool isPeak = true;
            for (int dy = -2; dy <= 2 && isPeak; ++dy)
            {
                for (int dx = -2; dx <= 2; ++dx)
                {
                    if (dx == 0 && dy == 0)
                        continue;
                    if (plane[static_cast<size_t>(y + dy) * width + (x + dx)] > center)
                    {
                        isPeak = false;
                        break;
                    }
                }
            }
            if (!isPeak)
                continue;

            // Estimate half-flux radius inside a 9x9 aperture around the peak.
            double fluxSum = 0.0;
            double weightedR = 0.0;
            const double bg = stats.median;
            for (int dy = -4; dy <= 4; ++dy)
            {
                for (int dx = -4; dx <= 4; ++dx)
                {
                    const double val = static_cast<double>(plane[static_cast<size_t>(y + dy) * width + (x + dx)]) - bg;
                    if (val <= 0.0)
                        continue;
                    const double r = std::hypot(static_cast<double>(dx), static_cast<double>(dy));
                    fluxSum += val;
                    weightedR += val * r;
                }
            }
            if (fluxSum > 0.0)
            {
                radiusSum += weightedR / fluxSum;
                ++metrics.count;
            }
        }
    }

    if (metrics.count > 0)
        metrics.meanHfrPx = radiusSum / static_cast<double>(metrics.count);
    return metrics;
}

void appendBe32(std::vector<uint8_t> &buf, uint32_t value)
{
    buf.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(value & 0xFF));
}

void appendPngChunk(std::vector<uint8_t> &out, const char type[4], std::span<const uint8_t> payload)
{
    appendBe32(out, static_cast<uint32_t>(payload.size()));
    const size_t typeOffset = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), payload.begin(), payload.end());
    const uLong crc = crc32(0L, out.data() + typeOffset, static_cast<uInt>(4 + payload.size()));
    appendBe32(out, static_cast<uint32_t>(crc));
}

std::expected<void, std::string> writeRgbPng(
    const std::filesystem::path &outputPath,
    int width,
    int height,
    std::span<const uint8_t> rgbPixels)
{
    const size_t stride = static_cast<size_t>(width) * 3;
    std::vector<uint8_t> rawRows;
    rawRows.reserve((stride + 1) * static_cast<size_t>(height));
    for (int y = 0; y < height; ++y)
    {
        rawRows.push_back(0); // Filter type 0 (None)
        const auto *row = rgbPixels.data() + static_cast<size_t>(y) * stride;
        rawRows.insert(rawRows.end(), row, row + stride);
    }

    uLongf compressedSize = compressBound(static_cast<uLong>(rawRows.size()));
    std::vector<uint8_t> compressed(compressedSize);
    const int zrc = compress2(compressed.data(), &compressedSize, rawRows.data(), static_cast<uLong>(rawRows.size()), 3);
    if (zrc != Z_OK)
        return std::unexpected(std::format("zlib compress2 failed: {}", zrc));
    compressed.resize(compressedSize);

    std::vector<uint8_t> png;
    png.reserve(compressed.size() + 128);
    static constexpr uint8_t kSignature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    png.insert(png.end(), std::begin(kSignature), std::end(kSignature));

    std::vector<uint8_t> ihdr;
    ihdr.reserve(13);
    appendBe32(ihdr, static_cast<uint32_t>(width));
    appendBe32(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(2); // color type: truecolor RGB
    ihdr.push_back(0); // compression
    ihdr.push_back(0); // filter
    ihdr.push_back(0); // interlace
    appendPngChunk(png, "IHDR", ihdr);
    appendPngChunk(png, "IDAT", compressed);
    appendPngChunk(png, "IEND", {});

    std::error_code ec;
    if (outputPath.has_parent_path())
        std::filesystem::create_directories(outputPath.parent_path(), ec);

    std::ofstream file(outputPath, std::ios::binary | std::ios::trunc);
    if (!file)
        return std::unexpected(std::format("failed to open PNG output: {}", outputPath.string()));
    file.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    if (!file)
        return std::unexpected(std::format("failed writing PNG output: {}", outputPath.string()));
    return {};
}

std::expected<FitsPreviewMetrics, std::string> decodeOpenFitsToPng(
    fitsfile *fptr,
    const std::filesystem::path &outputPngPath,
    int maxPreviewDimension)
{
    int status = 0;
    int bitpix = 0;
    int naxis = 0;
    long naxes[3] = {1, 1, 1};
    if (fits_get_img_param(fptr, 3, &bitpix, &naxis, naxes, &status) != 0)
        return std::unexpected(fitsErrorString(status));

    if (naxis < 2 || naxes[0] <= 0 || naxes[1] <= 0)
        return std::unexpected("FITS image has invalid dimensions");

    const int width = static_cast<int>(naxes[0]);
    const int height = static_cast<int>(naxes[1]);
    const int channels = (naxis >= 3 && naxes[2] == 3) ? 3 : 1;
    const size_t planePixels = static_cast<size_t>(width) * static_cast<size_t>(height);

    FitsPreviewMetrics metrics;
    metrics.width = width;
    metrics.height = height;
    metrics.channels = channels;

    auto readDoubleKey = [&](const char *key, double &target, bool *found = nullptr)
    {
        int keyStatus = 0;
        double value = 0.0;
        if (fits_read_key(fptr, TDOUBLE, key, &value, nullptr, &keyStatus) == 0)
        {
            target = value;
            if (found)
                *found = true;
        }
    };
    readDoubleKey("EXPTIME", metrics.exposureSeconds);
    if (metrics.exposureSeconds <= 0.0)
        readDoubleKey("EXPOSURE", metrics.exposureSeconds);
    readDoubleKey("CCD-TEMP", metrics.sensorTempC, &metrics.hasSensorTemp);
    double gainDouble = 0.0;
    readDoubleKey("GAIN", gainDouble, &metrics.hasGain);
    if (metrics.hasGain)
        metrics.gain = static_cast<int>(std::round(gainDouble));

    {
        int keyStatus = 0;
        char objectBuf[FLEN_VALUE]{};
        if (fits_read_key(fptr, TSTRING, "OBJECT", objectBuf, nullptr, &keyStatus) == 0)
            metrics.objectName = objectBuf;
    }

    std::vector<float> pixels(planePixels * static_cast<size_t>(channels));
    long fpixel[3] = {1, 1, 1};
    int anyNull = 0;
    if (fits_read_pix(fptr, TFLOAT, fpixel, static_cast<LONGLONG>(pixels.size()), nullptr, pixels.data(), &anyNull, &status) != 0)
        return std::unexpected(fitsErrorString(status));

    ChannelStats chStats[3];
    double shadow[3]{};
    double span[3]{};
    double midtone[3]{};

    for (int c = 0; c < channels; ++c)
    {
        const std::span<const float> plane(pixels.data() + static_cast<size_t>(c) * planePixels, planePixels);
        chStats[c] = computeChannelStats(plane);
        const double sigma = chStats[c].mad * 1.4826;
        shadow[c] = std::max(chStats[c].minVal, chStats[c].median - 2.8 * sigma);
        const double hi = std::max(chStats[c].maxVal, shadow[c] + std::max(sigma * 12.0, 1.0));
        span[c] = std::max(hi - shadow[c], 1e-6);
        const double normMed = std::clamp((chStats[c].median - shadow[c]) / span[c], 0.0, 1.0);
        midtone[c] = computeMidtoneForTarget(normMed, 0.14);
    }

    metrics.medianAdu = chStats[0].median;
    metrics.madAdu = chStats[0].mad;

    const auto starStats = estimateStarMetrics(std::span<const float>(pixels.data(), planePixels), width, height, chStats[0]);
    metrics.detectedStars = starStats.count;
    metrics.estimatedHfrPx = starStats.meanHfrPx;

    const int maxDim = std::max(64, maxPreviewDimension);
    const int scale = std::max(1, static_cast<int>(std::ceil(static_cast<double>(std::max(width, height)) / maxDim)));
    const int outW = std::max(1, width / scale);
    const int outH = std::max(1, height / scale);
    metrics.previewWidth = outW;
    metrics.previewHeight = outH;

    std::vector<uint8_t> rgb(static_cast<size_t>(outW) * static_cast<size_t>(outH) * 3);
    auto stretchByte = [&](int ch, float val) -> uint8_t
    {
        if (!std::isfinite(val))
            return 0;
        const double norm = std::clamp((static_cast<double>(val) - shadow[ch]) / span[ch], 0.0, 1.0);
        const double stretched = mtf(midtone[ch], norm);
        return static_cast<uint8_t>(std::clamp(std::round(stretched * 255.0), 0.0, 255.0));
    };

    // Flip vertically so FITS bottom-up origin renders right-side up in GTK.
    for (int y = 0; y < outH; ++y)
    {
        const int srcY = std::clamp(height - 1 - (y * scale), 0, height - 1);
        for (int x = 0; x < outW; ++x)
        {
            const int srcX = std::clamp(x * scale, 0, width - 1);
            const size_t srcIdx = static_cast<size_t>(srcY) * static_cast<size_t>(width) + static_cast<size_t>(srcX);
            const size_t dstIdx = (static_cast<size_t>(y) * static_cast<size_t>(outW) + static_cast<size_t>(x)) * 3;
            if (channels == 3)
            {
                rgb[dstIdx + 0] = stretchByte(0, pixels[srcIdx]);
                rgb[dstIdx + 1] = stretchByte(1, pixels[planePixels + srcIdx]);
                rgb[dstIdx + 2] = stretchByte(2, pixels[2 * planePixels + srcIdx]);
            }
            else
            {
                const uint8_t v = stretchByte(0, pixels[srcIdx]);
                rgb[dstIdx + 0] = v;
                rgb[dstIdx + 1] = v;
                rgb[dstIdx + 2] = v;
            }
        }
    }

    if (auto written = writeRgbPng(outputPngPath, outW, outH, rgb); !written)
        return std::unexpected(written.error());

    return metrics;
}
} // namespace

std::expected<FitsPreviewMetrics, std::string> renderFitsBufferToPng(
    std::span<const uint8_t> fitsBytes,
    const std::filesystem::path &outputPngPath,
    int maxPreviewDimension)
{
    if (fitsBytes.empty())
        return std::unexpected("empty FITS buffer");

    void *rawPtr = const_cast<uint8_t *>(fitsBytes.data());
    size_t rawSize = fitsBytes.size();
    FitsGuard guard;
    int status = 0;
    if (fits_open_memfile(&guard.ptr, "memory.fits", READONLY, &rawPtr, &rawSize, 0, nullptr, &status) != 0)
        return std::unexpected(fitsErrorString(status));

    return decodeOpenFitsToPng(guard.ptr, outputPngPath, maxPreviewDimension);
}

std::expected<FitsPreviewMetrics, std::string> renderFitsFileToPng(
    const std::filesystem::path &fitsPath,
    const std::filesystem::path &outputPngPath,
    int maxPreviewDimension)
{
    FitsGuard guard;
    int status = 0;
    if (fits_open_file(&guard.ptr, fitsPath.c_str(), READONLY, &status) != 0)
        return std::unexpected(fitsErrorString(status));

    return decodeOpenFitsToPng(guard.ptr, outputPngPath, maxPreviewDimension);
}

} // namespace starstudio
