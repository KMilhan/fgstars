/*
    Star Studio smoke tests

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef TEST_STARSTUDIO_SMOKE_H
#define TEST_STARSTUDIO_SMOKE_H

#include "config-kstars.h"

#include <QObject>

class TestStarStudioSmoke : public QObject
{
        Q_OBJECT

    public:
        explicit TestStarStudioSmoke(QObject *parent = nullptr);

    private Q_SLOTS:
        void testStartsAsStarStudioShell();
};

#endif // TEST_STARSTUDIO_SMOKE_H
