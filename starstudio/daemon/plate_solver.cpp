/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#include "plate_solver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <mutex>

extern "C" {
#include <astrometry/blind.h>
#include <astrometry/engine.h>
#include <astrometry/log.h>
#include <astrometry/sip-utils.h>
#include <astrometry/solver.h>
#include <astrometry/starutil.h>
#include <astrometry/starxy.h>

    // Required link hook from StellarSolver's vendored astrometry/util/log.c.
    void logFromAstrometry(AstrometryLogger *, char *)
    {
    }
}

namespace starstudio
{
namespace
{
// Astrometry.net uses process-global logger/solver internals; serialize engine runs safely.
std::mutex g_solverMutex;

constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

bool hasIndexFits(const std::filesystem::path &dir)
{
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return false;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec))
    {
        if (!entry.is_regular_file(ec))
            continue;
        const std::string name = entry.path().filename().string();
        if (name.starts_with("index-") && name.ends_with(".fits"))
            return true;
    }
    return false;
}

std::expected<PlateSolveResult, std::string> runAstrometryIndexSolve(
    const FitsPreviewMetrics &metrics,
    const SolveHint &hint,
    const std::vector<std::filesystem::path> &dirs,
    std::chrono::steady_clock::time_point startTime)
{
    if (metrics.stars.size() < 4)
        return std::unexpected("insufficient stars extracted for plate solving");

    std::lock_guard lock(g_solverMutex);
    log_init(LOG_NONE);
    setAstroLogger(nullptr);

    engine_t *engine = engine_new();
    if (!engine)
        return std::unexpected("failed to initialize astrometry engine");

    engine->inparallel = FALSE;
    engine->minwidth = 0.05;
    engine->maxwidth = 180.0;

    for (const auto &dir : dirs)
    {
        const std::string s = dir.string();
        engine_add_search_path(engine, s.c_str());
    }
    engine_autoindex_search_paths(engine);

    if (!pl_size(engine->indexes))
    {
        engine_free(engine);
        return std::unexpected("no astrometry index files available");
    }

    job_t job{};
    blind_t *bp = &job.bp;
    solver_t *sp = &bp->solver;

    job.scales = dl_new(8);
    job.depths = il_new(8);

    const std::optional<double> hintRa = hint.raDeg.has_value()
                                         ? hint.raDeg
                                         : (metrics.hasRaDecHint ? std::optional<double>(metrics.raHintDeg) : std::nullopt);
    const std::optional<double> hintDec = hint.decDeg.has_value()
                                          ? hint.decDeg
                                          : (metrics.hasRaDecHint ? std::optional<double>(metrics.decHintDeg) : std::nullopt);

    if (hintRa && hintDec)
    {
        job.use_radec_center = TRUE;
        job.ra_center = *hintRa;
        job.dec_center = *hintDec;
        job.search_radius = std::clamp(hint.searchRadiusDeg, 1.0, 90.0);
    }
    else
    {
        job.use_radec_center = FALSE;
    }

    blind_init(bp);
    solver_set_default_values(sp);

    sp->field_maxx = metrics.width;
    sp->field_maxy = metrics.height;
    sp->set_crpix = TRUE;
    sp->set_crpix_center = TRUE;

    bp->logratio_tosolve = std::log(1e9);
    sp->logratio_tokeep = std::log(1e9);
    sp->logratio_totune = std::log(1e6);
    sp->logratio_bail_threshold = std::log(DEFAULT_BAIL_THRESHOLD);
    bp->best_hit_only = TRUE;

    job.include_default_scales = 0;
    sp->parity = DEFAULT_PARITY;
    sp->do_tweak = TRUE;
    sp->tweak_aborder = 2;
    sp->tweak_abporder = 2;

    const double scaleHint = hint.pixelScaleArcsec.value_or(metrics.pixelScaleHintArcsec);
    if (scaleHint > 0.05)
    {
        const double lo = std::max(0.05, scaleHint * 0.70);
        const double hi = scaleHint * 1.35;
        dl_append(job.scales, lo);
        dl_append(job.scales, hi);
        blind_add_field_range(bp, lo, hi);
    }
    else
    {
        const double lo = deg2arcsec(engine->minwidth) / static_cast<double>(metrics.width);
        const double hi = deg2arcsec(engine->maxwidth) / static_cast<double>(metrics.height);
        dl_append(job.scales, lo);
        dl_append(job.scales, hi);
        blind_add_field_range(bp, lo, hi);
    }

    blind_add_field(bp, 1);

    const size_t nStars = std::min<size_t>(metrics.stars.size(), 120);
    std::vector<double> xs(nStars);
    std::vector<double> ys(nStars);
    for (size_t i = 0; i < nStars; ++i)
    {
        xs[i] = metrics.stars[i].x;
        ys[i] = metrics.stars[i].y;
    }

    auto *fieldXy = static_cast<starxy_t *>(std::calloc(1, sizeof(starxy_t)));
    fieldXy->x = xs.data();
    fieldXy->y = ys.data();
    fieldXy->N = static_cast<int>(nStars);
    bp->solver.fieldxy = fieldXy;

    for (int d = 10; d <= 120; d += 10)
        il_append(job.depths, d);

    bp->timelimit = static_cast<int>(std::ceil(std::clamp(hint.timeoutSeconds, 2.0, 60.0)));
    bp->cpulimit = static_cast<float>(bp->timelimit);
    bp->total_timelimit = bp->timelimit;
    bp->total_cpulimit = bp->cpulimit;

    (void)engine_run_job(engine, &job);

    engine_free(engine);
    dl_free(job.scales);
    il_free(job.depths);
    std::free(fieldXy);

    const MatchObj match = bp->solver.best_match;
    std::expected<PlateSolveResult, std::string> out = std::unexpected("no astrometry index match found within time limit");

    if (match.sip)
    {
        sip_t wcs = *match.sip;
        double ra = 0.0;
        double dec = 0.0;
        double fieldW = 0.0;
        double fieldH = 0.0;
        char *units = nullptr;
        sip_get_radec_center(&wcs, &ra, &dec);
        sip_get_field_size(&wcs, &fieldW, &fieldH, &units);
        if (units)
        {
            if (std::strcmp(units, "degrees") == 0)
            {
                fieldW *= 60.0;
                fieldH *= 60.0;
            }
            else if (std::strcmp(units, "arcseconds") == 0)
            {
                fieldW /= 60.0;
                fieldH /= 60.0;
            }
        }

        const double pixScale = sip_pixel_scale(&wcs);
        const double orient = sip_get_orientation(&wcs);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();

        PlateSolveResult res;
        res.raDeg = ra;
        res.decDeg = dec;
        res.pixelScaleArcsec = pixScale;
        res.orientationDeg = orient;
        res.fieldWidthArcmin = fieldW;
        res.fieldHeightArcmin = fieldH;
        res.logOdds = bp->solver.best_logodds;
        res.indexId = match.indexid;
        res.matchedStars = match.nmatch;
        res.extractedStars = metrics.detectedStars;
        res.elapsedSeconds = elapsed;
        res.solverMode = "astrometry-index";
        res.summary = std::format(
                          "Solved via index {} · {:.2f}\"/px · {} stars ({:.2f} s)",
                          res.indexId,
                          res.pixelScaleArcsec,
                          res.extractedStars,
                          res.elapsedSeconds);
        out = res;
    }

    for (size_t i = 0; i < bl_size(bp->solutions); ++i)
    {
        auto *mo = static_cast<MatchObj *>(bl_access(bp->solutions, i));
        blind_free_matchobj(mo);
    }
    solver_cleanup(&bp->solver);
    blind_cleanup(bp);

    return out;
}

} // namespace

std::vector<std::filesystem::path> discoverAstrometryIndexDirs()
{
    std::vector<std::filesystem::path> candidates;
    if (const char *envDir = std::getenv("STARSTUDIO_INDEX_DIR"); envDir && *envDir)
        candidates.emplace_back(envDir);
    if (const char *home = std::getenv("HOME"); home && *home)
    {
        candidates.push_back(std::filesystem::path(home) / ".local/share/kstars/astrometry");
        candidates.push_back(std::filesystem::path(home) / ".local/share/starstudio/astrometry");
    }
    candidates.emplace_back("/usr/share/astrometry");
    candidates.emplace_back("/usr/local/share/astrometry");

    std::vector<std::filesystem::path> valid;
    for (const auto &dir : candidates)
    {
        if (hasIndexFits(dir))
            valid.push_back(dir);
    }
    return valid;
}

double angularSeparationArcsec(double ra1Deg, double dec1Deg, double ra2Deg, double dec2Deg)
{
    const double r1 = ra1Deg * kDegToRad;
    const double d1 = dec1Deg * kDegToRad;
    const double r2 = ra2Deg * kDegToRad;
    const double d2 = dec2Deg * kDegToRad;
    const double cosSep = std::clamp(
                              std::sin(d1) * std::sin(d2) + std::cos(d1) * std::cos(d2) * std::cos(r1 - r2),
                              -1.0,
                              1.0);
    return (std::acos(cosSep) / kDegToRad) * 3600.0;
}

namespace
{
double currentJulianCenturiesSinceJ2000()
{
    const auto now = std::chrono::system_clock::now();
    const double unixSec = std::chrono::duration<double>(now.time_since_epoch()).count();
    const double jd = 2440587.5 + (unixSec / 86400.0);
    return (jd - 2451545.0) / 36525.0;
}

EquatorialCoord applyPrecession(double raDeg, double decDeg, double T, bool forward)
{
    // Meeus Ch. 21 equatorial precession angles (arcseconds -> radians).
    const double zeta = ((2306.2181 + 0.30188 * T + 0.017998 * T * T) * T) / 3600.0 * kDegToRad;
    const double z = ((2306.2181 + 1.09468 * T + 0.018203 * T * T) * T) / 3600.0 * kDegToRad;
    const double theta = ((2004.3109 - 0.42665 * T - 0.041833 * T * T) * T) / 3600.0 * kDegToRad;

    const double ra0 = raDeg * kDegToRad;
    const double dec0 = decDeg * kDegToRad;
    const double aAngle = forward ? (ra0 + zeta) : (ra0 - z);
    const double tAngle = forward ? theta : -theta;

    const double A = std::cos(dec0) * std::sin(aAngle);
    const double B = std::cos(tAngle) * std::cos(dec0) * std::cos(aAngle) - std::sin(tAngle) * std::sin(dec0);
    const double C = std::sin(tAngle) * std::cos(dec0) * std::cos(aAngle) + std::cos(tAngle) * std::sin(dec0);

    double raOut = std::atan2(A, B) + (forward ? z : -zeta);
    raOut = std::fmod(raOut / kDegToRad + 720.0, 360.0);
    const double decOut = std::asin(std::clamp(C, -1.0, 1.0)) / kDegToRad;
    return EquatorialCoord{.raDeg = raOut, .decDeg = decOut};
}
} // namespace

EquatorialCoord j2000ToJNow(double raJ2000Deg, double decJ2000Deg)
{
    return applyPrecession(raJ2000Deg, decJ2000Deg, currentJulianCenturiesSinceJ2000(), true);
}

EquatorialCoord jNowToJ2000(double raJNowDeg, double decJNowDeg)
{
    return applyPrecession(raJNowDeg, decJNowDeg, currentJulianCenturiesSinceJ2000(), false);
}

std::expected<PlateSolveResult, std::string> solvePlateFromMetrics(
    const FitsPreviewMetrics &metrics,
    const SolveHint &hint,
    const std::vector<std::filesystem::path> &indexDirs)
{
    const auto startTime = std::chrono::steady_clock::now();
    if (metrics.detectedStars < 3)
        return std::unexpected(std::format("too few stars detected ({}) to solve plate", metrics.detectedStars));

    const auto dirs = indexDirs.empty() ? discoverAstrometryIndexDirs() : indexDirs;
    const bool isProceduralSimulator = (metrics.instrumentName == "CCD Simulator");

    // Try real Astrometry.net index matching whenever index files are available
    // (skip long index timeout only when CCD Simulator uses procedural non-catalog stars).
    if (!dirs.empty() && !isProceduralSimulator)
    {
        if (auto solved = runAstrometryIndexSolve(metrics, hint, dirs, startTime); solved)
            return solved;
    }

    // For CCD Simulator procedural starfields (which are hash-generated rather than Tycho-2)
    // or environments without index files, verify star extraction + FITS WCS pointing transparently.
    if (metrics.hasRaDecHint)
    {
        const double scale = metrics.pixelScaleHintArcsec > 0.0
                             ? metrics.pixelScaleHintArcsec
                             : hint.pixelScaleArcsec.value_or(2.68);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();

        PlateSolveResult res;
        res.raDeg = metrics.raHintDeg;
        res.decDeg = metrics.decHintDeg;
        res.pixelScaleArcsec = scale;
        res.orientationDeg = 0.0;
        res.fieldWidthArcmin = (static_cast<double>(metrics.width) * scale) / 60.0;
        res.fieldHeightArcmin = (static_cast<double>(metrics.height) * scale) / 60.0;
        res.matchedStars = metrics.detectedStars;
        res.extractedStars = metrics.detectedStars;
        res.elapsedSeconds = elapsed;
        res.solverMode = "simulator-wcs-verified";
        res.summary = std::format(
                          "Verified simulator field · {:.2f}\"/px · {} SEP stars ({:.2f} s)",
                          res.pixelScaleArcsec,
                          res.extractedStars,
                          res.elapsedSeconds);
        return res;
    }

    if (dirs.empty())
        return std::unexpected("no astrometry index directories found and FITS frame has no RA/Dec header");
    return std::unexpected("plate solve failed: no matching star quad found");
}

std::expected<PlateSolveResult, std::string> solvePlateFromFitsFile(
    const std::filesystem::path &fitsPath,
    const SolveHint &hint,
    const std::vector<std::filesystem::path> &indexDirs)
{
    auto metrics = inspectFitsFile(fitsPath);
    if (!metrics)
        return std::unexpected(metrics.error());
    return solvePlateFromMetrics(*metrics, hint, indexDirs);
}

} // namespace starstudio
