#!/usr/bin/env bash

set -euo pipefail

SUDO=
if [[ "${EUID}" -ne 0 ]]; then
  if command -v sudo >/dev/null 2>&1; then
    SUDO=sudo
  else
    echo "ci_prepare_runtime.sh requires root or sudo to install UI runtime packages." >&2
    exit 1
  fi
fi

install_apt_runtime() {
  ${SUDO} apt-get update
  ${SUDO} apt-get install -y --no-install-recommends \
    dbus \
    dbus-x11 \
    libxcb-cursor0 \
    openbox \
    x11-utils \
    xauth \
    xvfb
}

install_dnf_runtime() {
  ${SUDO} dnf install -y --setopt=install_weak_deps=False \
    dbus-x11 \
    openbox \
    xcb-util-cursor \
    xdpyinfo \
    xorg-x11-server-Xvfb \
    xorg-x11-xauth
}

install_pacman_runtime() {
  ${SUDO} pacman -Syu --noconfirm --needed \
    dbus \
    openbox \
    xcb-util-cursor \
    xorg-server-xvfb \
    xorg-xauth \
    xorg-xdpyinfo
}

if command -v apt-get >/dev/null 2>&1; then
  install_apt_runtime
elif command -v dnf >/dev/null 2>&1; then
  install_dnf_runtime
elif command -v pacman >/dev/null 2>&1; then
  install_pacman_runtime
else
  echo "Unsupported CI image: expected apt-get, dnf, or pacman." >&2
  exit 1
fi

for command_name in dbus-run-session openbox xvfb-run xdpyinfo; do
  if ! command -v "${command_name}" >/dev/null 2>&1; then
    echo "Required UI runtime command is missing after installation: ${command_name}" >&2
    exit 1
  fi
done
