#!/usr/bin/env bash
# Install everything needed to build, test and package Dupleo on Debian or Ubuntu.
set -euo pipefail

sudo apt-get update
sudo apt-get install --no-install-recommends \
    build-essential cmake pkg-config git \
    qt6-base-dev qt6-declarative-dev qt6-pdf-dev qt6-tools-dev qt6-l10n-tools \
    qt6-svg-plugins qt6-image-formats-plugins qt6-wayland \
    libkf6kirigami-dev libkf6kirigami-platform-dev extra-cmake-modules \
    qml6-module-org-kde-kirigami qml6-module-qtquick-controls \
    qml6-module-qtquick-layouts qml6-module-qtquick-dialogs \
    qml6-module-org-kde-qqc2desktopstyle qml6-module-org-kde-breeze \
    zlib1g-dev libtiff-dev \
    sane-utils sane-airscan libsane-hpaio avahi-utils \
    xdg-utils poppler-utils desktop-file-utils imagemagick
