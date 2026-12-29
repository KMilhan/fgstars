/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "fits_preview.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <extract.h>
#include <fitsio.h>
#include <format>
#include <fstream>
#include <memory>
#include <sep.h>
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
    char text[FLEN_STATUS] {};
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

double computeMidtoneForTarget(double normalizedMedian, double targetBg = 0.14)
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

struct StarExtractionResult
{
    std::vector<ExtractedStar> stars;
    double meanHfrPx = 0.0;
};

StarExtractionResult extractStarsWithSep(
    std::span<const float> plane,
    int width,
    int height,
    const ChannelStats &stats)
{
    StarExtractionResult out;
    if (width < 16 || height < 16)
        return out;

    std::vector<float> work(plane.begin(), plane.end());
    SEP::sep_image im
    {
        .data = work.data(),
        .noise = nullptr,
        .mask = nullptr,
        .segmap = nullptr,
        .dtype = SEP_TFLOAT,
        .ndtype = 0,
        .mdtype = 0,
        .sdtype = 0,
        .raw_w = width,
        .raw_h = height,
        .w = width,
        .h = height,
        .noiseval = 0.0,
        .noise_type = SEP_NOISE_NONE,
        .gain = 1.0,
        .maskthresh = 0.0,
    };

    SEP::sep_bkg *bkg = nullptr;
    const int tileW = std::clamp(width / 8, 16, 64);
    const int tileH = std::clamp(height / 8, 16, 64);
    if (SEP::sep_background(&im, tileW, tileH, 3, 3, 0.0, &bkg) != 0 || !bkg)
        return out;

    auto cleanupBkg = [&]()
    {
        if (bkg)
        {
            SEP::sep_bkg_free(bkg);
            bkg = nullptr;
        }
    };

    if (SEP::sep_bkg_subarray(bkg, work.data(), SEP_TFLOAT) != 0)
    {
        cleanupBkg();
        return out;
    }

    const float rms = std::max(bkg->globalrms, static_cast<float>(stats.mad * 1.4826));
    const float threshold = std::max(rms * 2.5f, 1e-4f);
    float convKernel[9] =
    {
        1.0f, 2.0f, 1.0f,
        2.0f, 4.0f, 2.0f,
        1.0f, 2.0f, 1.0f,
    };

    SEP::Extract extractor;
    SEP::sep_catalog *catalog = nullptr;
    const int status = extractor.sep_extract(
                           &im,
                           threshold,
                           SEP_THRESH_ABS,
                           4,
                           convKernel,
                           3,
                           3,
                           SEP_FILTER_CONV,
                           32,
                           0.005,
                           1,
                           1.0,
                           &catalog);

    if (status == 0 && catalog && catalog->nobj > 0)
    {
        out.stars.reserve(static_cast<size_t>(catalog->nobj));
        double hfrSum = 0.0;
        int hfrCount = 0;

        for (int i = 0; i < catalog->nobj; ++i)
        {
            const double x = catalog->x[i];
            const double y = catalog->y[i];
            const double flux = catalog->flux[i];
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(flux) || flux <= 0.0)
                continue;
            if (x < 2.0 || y < 2.0 || x >= width - 2.0 || y >= height - 2.0)
                continue;

            double sumFlux = 0.0;
            double sumErr = 0.0;
            double sumArea = 0.0;
            short flag = 0;
            const double apRadius = 8.0;
            (void)SEP::sep_sum_circle(&im, x, y, apRadius, 0, 5, 0, &sumFlux, &sumErr, &sumArea, &flag);

            double hfr = 0.0;
            if (sumFlux > 0.0)
            {
                double reqFrac[1] = {0.5};
                double outRad[1] = {0.0};
                short rflag = 0;
                if (SEP::sep_flux_radius(&im, x, y, apRadius * 1.5, 0, 5, 0, &sumFlux, reqFrac, 1, outRad, &rflag) == 0 &&
                        std::isfinite(outRad[0]) && outRad[0] > 0.2 && outRad[0] < apRadius * 1.5)
                {
                    hfr = outRad[0];
                    hfrSum += hfr;
                    ++hfrCount;
                }
            }

            out.stars.push_back(ExtractedStar
            {
                .x = x,
                .y = y,
                .flux = sumFlux > 0.0 ? sumFlux : flux,
                .hfrPx = hfr,
            });
        }

        std::sort(out.stars.begin(), out.stars.end(), [](const ExtractedStar & a, const ExtractedStar & b)
        {
            return a.flux > b.flux;
        });
        if (out.stars.size() > 250)
            out.stars.resize(250);

        if (hfrCount > 0)
            out.meanHfrPx = hfrSum / static_cast<double>(hfrCount);
    }

    if (catalog)
        SEP::Extract::sep_catalog_free(catalog);
    cleanupBkg();
    return out;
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

std::string trimCopy(std::string value)
{
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t'))
        value.pop_back();
    size_t start = 0;
    while (start < value.size() && (value[start] == ' ' || value[start] == '\t'))
        ++start;
    return value.substr(start);
}

std::expected<FitsPreviewMetrics, std::string> decodeOpenFits(
    fitsfile *fptr,
    const std::filesystem::path *outputPngPath,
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
        if (fits_read_key(fptr, TDOUBLE, key, &value, nullptr, &keyStatus) == 0 && std::isfinite(value))
        {
            target = value;
            if (found)
                *found = true;
        }
    };
    auto readStringKey = [&](const char *key) -> std::string
    {
        int keyStatus = 0;
        char buf[FLEN_VALUE]{};
        if (fits_read_key(fptr, TSTRING, key, buf, nullptr, &keyStatus) == 0)
            return trimCopy(buf);
        return {};
    };

    readDoubleKey("EXPTIME", metrics.exposureSeconds);
    if (metrics.exposureSeconds <= 0.0)
        readDoubleKey("EXPOSURE", metrics.exposureSeconds);
    readDoubleKey("CCD-TEMP", metrics.sensorTempC, &metrics.hasSensorTemp);
    double gainDouble = 0.0;
    readDoubleKey("GAIN", gainDouble, &metrics.hasGain);
    if (metrics.hasGain)
        metrics.gain = static_cast<int>(std::round(gainDouble));

    bool hasRa = false;
    bool hasDec = false;
    readDoubleKey("RA", metrics.raHintDeg, &hasRa);
    readDoubleKey("DEC", metrics.decHintDeg, &hasDec);
    metrics.hasRaDecHint = hasRa && hasDec;

    readDoubleKey("SCALE", metrics.pixelScaleHintArcsec);
    if (metrics.pixelScaleHintArcsec <= 0.0)
    {
        double pixUm = 0.0;
        double focalMm = 0.0;
        readDoubleKey("XPIXSZ", pixUm);
        if (pixUm <= 0.0)
            readDoubleKey("PIXSIZE1", pixUm);
        readDoubleKey("FOCALLEN", focalMm);
        if (pixUm > 0.0 && focalMm > 0.0)
            metrics.pixelScaleHintArcsec = (pixUm / focalMm) * 206.265;
    }

    metrics.objectName = readStringKey("OBJECT");
    metrics.instrumentName = readStringKey("INSTRUME");

    std::vector<float> pixels(planePixels * static_cast<size_t>(channels));
    long fpixel[3] = {1, 1, 1};
    int anyNull = 0;
    if (fits_read_pix(fptr, TFLOAT, fpixel, static_cast<LONGLONG>(pixels.size()), nullptr, pixels.data(), &anyNull,
                      &status) != 0)
        return std::unexpected(fitsErrorString(status));

    ChannelStats chStats[3];
    double shadow[3] {};
    double span[3] {};
    double midtone[3] {};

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

    auto sepResult = extractStarsWithSep(std::span<const float>(pixels.data(), planePixels), width, height, chStats[0]);
    metrics.detectedStars = static_cast<int>(sepResult.stars.size());
    metrics.estimatedHfrPx = sepResult.meanHfrPx;
    metrics.stars = std::move(sepResult.stars);

    if (outputPngPath)
    {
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

        if (auto written = writeRgbPng(*outputPngPath, outW, outH, rgb); !written)
            return std::unexpected(written.error());
    }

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

    return decodeOpenFits(guard.ptr, &outputPngPath, maxPreviewDimension);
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

    return decodeOpenFits(guard.ptr, &outputPngPath, maxPreviewDimension);
}

std::expected<FitsPreviewMetrics, std::string> inspectFitsFile(const std::filesystem::path &fitsPath)
{
    FitsGuard guard;
    int status = 0;
    if (fits_open_file(&guard.ptr, fitsPath.c_str(), READONLY, &status) != 0)
        return std::unexpected(fitsErrorString(status));

    return decodeOpenFits(guard.ptr, nullptr, 1600);
}

DriftMeasurement measureStarCentroidDrift(
    std::span<const ExtractedStar> referenceStars,
    std::span<const ExtractedStar> currentStars,
    double pixelScaleArcsec)
{
    DriftMeasurement result;
    if (referenceStars.empty() || currentStars.empty())
        return result;

    const size_t maxRef = std::min<size_t>(referenceStars.size(), 40);
    const size_t maxCur = std::min<size_t>(currentStars.size(), 60);
    constexpr double kMaxMatchRadiusPx = 35.0;

    std::vector<double> dxs;
    std::vector<double> dys;
    dxs.reserve(maxRef);
    dys.reserve(maxRef);

    for (size_t i = 0; i < maxRef; ++i)
    {
        double bestDist2 = kMaxMatchRadiusPx * kMaxMatchRadiusPx;
        double bestDx = 0.0;
        double bestDy = 0.0;
        bool matched = false;
        for (size_t j = 0; j < maxCur; ++j)
        {
            const double dx = currentStars[j].x - referenceStars[i].x;
            const double dy = currentStars[j].y - referenceStars[i].y;
            const double d2 = dx * dx + dy * dy;
            if (d2 < bestDist2)
            {
                bestDist2 = d2;
                bestDx = dx;
                bestDy = dy;
                matched = true;
            }
        }
        if (matched)
        {
            dxs.push_back(bestDx);
            dys.push_back(bestDy);
        }
    }

    if (dxs.empty())
        return result;

    const size_t mid = dxs.size() / 2;
    std::nth_element(dxs.begin(), dxs.begin() + static_cast<ptrdiff_t>(mid), dxs.end());
    std::nth_element(dys.begin(), dys.begin() + static_cast<ptrdiff_t>(mid), dys.end());

    result.valid = true;
    result.matchedStars = static_cast<int>(dxs.size());
    result.dxPx = dxs[mid];
    result.dyPx = dys[mid];
    result.totalPx = std::hypot(result.dxPx, result.dyPx);
    result.totalArcsec = result.totalPx * (pixelScaleArcsec > 0.0 ? pixelScaleArcsec : 1.2);
    return result;
}

} // namespace starstudio
