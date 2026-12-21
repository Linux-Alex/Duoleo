# Dupleo

**Scan. Flip. Combine. Compress.**

Dupleo is a Linux desktop application for scanning both sides of a stack through a simplex automatic document feeder and exporting an email-friendly PDF. Its image processing, PDF rendering, session storage and compression run locally.

## Install on Kubuntu 26.04

Install the AMD64 package from this checkout.

```bash
sudo apt install ./build/packages/dupleo_0.1.0_amd64.deb
dupleo --demo
```

Dupleo appears under Graphics in the application launcher. The sample uses a virtual feeder. Select **Start scanning**, then **Ready to scan backs** to run both passes.

To remove the package, run `sudo apt remove dupleo`. Your Dupleo sessions and settings remain in your home directory.

## Scan a document

1. Open **Scanner → Discover and configure**. Enter the scanner IP and choose a discovered backend and its ADF source. A4 landscape at 300 DPI in colour is the default when supported.
2. Load the fronts in the feeder. Choose **New manual duplex scan**, then **Start scanning**.
3. When prompted, turn the whole stack over and reload it without changing the order of the sheets. Choose **Ready to scan backs**.
4. Review the reconstructed pages. If counts differ, scan additional backs, rescan or open **Assign pages** to rearrange the two passes and place blanks explicitly.
5. Generate PDF variants and check their actual file sizes. Double-click a profile to inspect it. Use **Compression → Compare original and selected PDF** to inspect both copies at the same zoom.
6. Save a PDF or export all generated variants. **Compose email with attachment** saves the selected file and asks the configured desktop composer to open it. Check the attachment in the draft before sending.

Use **Scanner → Calibrate manual duplex** with two or three numbered sheets to save the feeder’s page order and rotations. Run calibration again if you change the backend or how you flip the stack.

The default scanner is `192.168.1.153`. Local discovery identified an HP DeskJet Ink Advantage 5200 with a simplex ADF. See [Scanner investigation](docs/scanner-investigation.md) for backend options and measured capabilities.

## Build from source

```bash
./scripts/install-dependencies.sh
./scripts/build.sh
./scripts/run-dev.sh --demo
./scripts/package-deb.sh
```

The dependency script uses APT and asks for administrator privileges. Dupleo itself runs without administrator privileges. The build requires GCC or Clang with C++20, CMake 3.21+, Qt 6.10+ Widgets, Concurrent, Network, PDF and PDF Widgets, zlib and libtiff development headers. Qt Linguist tooling builds the Slovenian and German catalogs. Qt Test is required when tests are enabled.

At runtime, the package uses Qt 6, the Qt image format plugins, zlib, libtiff, `scanimage` from sane-utils, sane-airscan and xdg-utils. Install HPLIP’s SANE backend if you use the HP backend. Install Qt Wayland for a native Wayland session. `airscan-discover`, Avahi CLI tools and Poppler CLI tools are useful for diagnostics and verification.

For a user-local source installation and removal:

```bash
cmake --install build --prefix "$HOME/.local"
./scripts/uninstall.sh
```

## Sessions and verification

Settings are written through Qt under `$XDG_CONFIG_HOME/dupleo/` or `~/.config/dupleo/`. Originals, session metadata and generated PDF variants are kept under `$XDG_STATE_HOME/dupleo/sessions/` or `~/.local/state/dupleo/sessions/`. Recover sessions via **File → Recover or delete sessions**. Automatic cleanup of completed sessions is opt-in. Exported files remain where you saved them.

Run `ctest --test-dir build --output-on-failure` for the core and offscreen UI suites. To run read-only capability queries for the project scanner, use `DUPLEO_PROBE_IP=192.168.1.153 QT_QPA_PLATFORM=offscreen build/dupleo_tests scannerDiscovery`. The virtual SANE integration test uses SANE's `test` device. Neither test runs a physical acquisition.

Imported PDFs are rasterized one page at a time for editing and compression. Searchable text, annotations and vector content from those PDF files are flattened in the export. Landscape and portrait output use A4 with proportional image fit. The Slovenian and German catalogs are prepared for translation and currently fall back to English for unfinished strings.

See [Architecture](docs/architecture.md) for the processing and recovery design.
