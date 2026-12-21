#!/usr/bin/env bash
set -euo pipefail

sudo apt-get update
sudo apt-get install build-essential cmake pkg-config git qt6-base-dev qt6-pdf-dev \
    qt6-tools-dev qt6-l10n-tools qt6-svg-plugins qt6-image-formats-plugins qt6-wayland \
    zlib1g-dev libtiff-dev sane-utils sane-airscan libsane-hpaio avahi-utils \
    xdg-utils poppler-utils desktop-file-utils
