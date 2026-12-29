#!/usr/bin/env bash

set -euo pipefail

SUDO=
if [[ "${EUID}" -ne 0 ]]; then
  if command -v sudo >/dev/null 2>&1; then
    SUDO=sudo
  else
    echo "ci_prepare_build_deps.sh requires root or sudo to install build packages." >&2
    exit 1
  fi
fi

export DEBIAN_FRONTEND=noninteractive

install_apt() {
  ${SUDO} apt-get update
  ${SUDO} apt-get install -y --no-install-recommends \
    astrometry.net \
    build-essential \
    ccache \
    cmake \
    dbus \
    extra-cmake-modules \
    gettext \
    git \
    libcfitsio-dev \
    libcurl4-openssl-dev \
    liberfa-dev \
    libeigen3-dev \
    libgl-dev \
    libgsl-dev \
    libindi-dev \
    libkf6config-dev \
    libkf6configwidgets-dev \
    libkf6crash-dev \
    libkf6dbusaddons-dev \
    libkf6guiaddons-dev \
    libkf6i18n-dev \
    libkf6kio-dev \
    libkf6newstuff-dev \
    libkf6notifications-dev \
    libkf6notifyconfig-dev \
    libkf6plotting-dev \
    libkf6widgetsaddons-dev \
    libkf6xmlgui-dev \
    libnova-dev \
    libopencv-dev \
    libqt6sql6-sqlite \
    libqt6svg6-dev \
    libraw-dev \
    libsecret-1-dev \
    libstellarsolver-dev \
    ninja-build \
    pkg-config \
    python3 \
    python3-pip \
    qt6-base-dev \
    qt6-base-dev-tools \
    qt6-declarative-dev \
    qt6-graphs-dev \
    qt6-multimedia-dev \
    qt6-positioning-dev \
    qt6-websockets-dev \
    qtkeychain-qt6-dev \
    wcslib-dev \
    xplanet \
    zlib1g-dev
}

install_dnf() {
  ${SUDO} dnf install -y --setopt=install_weak_deps=False \
    astrometry \
    ccache \
    cfitsio-devel \
    cmake \
    dbus \
    erfa-devel \
    extra-cmake-modules \
    gcc-c++ \
    gettext \
    git \
    gsl-devel \
    kf6-kconfig-devel \
    kf6-kconfigwidgets-devel \
    kf6-kcrash-devel \
    kf6-kdbusaddons-devel \
    kf6-kguiaddons-devel \
    kf6-ki18n-devel \
    kf6-kio-devel \
    kf6-knewstuff-devel \
    kf6-knotifications-devel \
    kf6-knotifyconfig-devel \
    kf6-kplotting-devel \
    kf6-kwidgetsaddons-devel \
    kf6-kxmlgui-devel \
    libcurl-devel \
    libindi-devel \
    libnova-devel \
    libsecret-devel \
    LibRaw-devel \
    make \
    mesa-libGL-devel \
    ninja-build \
    opencv-devel \
    pkgconf-pkg-config \
    python3 \
    python3-pip \
    qt6-qtbase-devel \
    qt6-qtdeclarative-devel \
    qt6-qtgraphs-devel \
    qt6-qtmultimedia-devel \
    qt6-qtpositioning-devel \
    qt6-qtsvg-devel \
    qt6-qttools-devel \
    qt6-qtwebsockets-devel \
    qtkeychain-qt6-devel \
    stellarsolver-devel \
    wcslib-devel \
    xplanet \
    zlib-devel
}

install_pacman() {
  ${SUDO} pacman -Syu --noconfirm --needed \
    base-devel \
    ccache \
    cfitsio \
    cmake \
    curl \
    dbus \
    eigen \
    erfa \
    extra-cmake-modules \
    gettext \
    git \
    gsl \
    kconfig \
    kconfigwidgets \
    kcrash \
    kdbusaddons \
    kguiaddons \
    ki18n \
    kio \
    knewstuff \
    knotifications \
    knotifyconfig \
    kplotting \
    kwidgetsaddons \
    kxmlgui \
    libindi \
    libnova \
    libraw \
    libsecret \
    ninja \
    opencv \
    pkgconf \
    python \
    python-pip \
    qt6-base \
    qt6-declarative \
    qt6-graphs \
    qt6-multimedia \
    qt6-positioning \
    qt6-svg \
    qt6-tools \
    qt6-websockets \
    qtkeychain-qt6 \
    stellarsolver \
    wcslib \
    xplanet \
    zlib
}

if command -v apt-get >/dev/null 2>&1; then
  install_apt
elif command -v dnf >/dev/null 2>&1; then
  install_dnf
elif command -v pacman >/dev/null 2>&1; then
  install_pacman
else
  echo "Unsupported CI image: expected apt-get, dnf, or pacman." >&2
  exit 1
fi

ccache --set-config=max_size=8G
