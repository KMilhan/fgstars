/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

// Headless Qt-free shim for vendored StellarSolver's astrometry/util/log.c.
#ifdef __cplusplus
struct AstrometryLogger;
extern "C" {
#else
typedef struct AstrometryLogger AstrometryLogger;
#endif

void logFromAstrometry(AstrometryLogger *astroLogger, char *text);

#ifdef __cplusplus
}
#endif
