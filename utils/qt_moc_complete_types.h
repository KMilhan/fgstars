/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

// GCC 16 diagnoses Qt MOC aggregation when a type is first inspected through
// QMetaType while still forward-declared and then defined later in the same
// generated translation unit. Keep those QObject/domain types complete before
// KStarsLib MOC code is compiled instead of weakening warning policy.
#include "ekos/capture/sequencejob.h"
#include "ekos/scheduler/taskqueue/queue/queueitem.h"
#include "indi/indigps.h"
#include "indi/indirotator.h"
#include "skyobjects/skyobject.h"
#include "tools/whatsinteresting/wiview.h"
