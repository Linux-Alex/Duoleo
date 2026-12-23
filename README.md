# Dupleo

<img src="docs/screenshots/landing.png" alt="The Dupleo welcome screen" width="820">

**Scan. Flip. Combine. Compress.**

Dupleo is a Linux desktop application for scanning **both sides of a paper stack through a
single-sided (simplex) automatic document feeder** and exporting an email-friendly PDF. It
does the manual-duplex trick for you: scan the fronts, flip the whole stack back into the
feeder, scan the backs, and Dupleo interleaves the two passes into a correctly ordered
document.

Everything happens on your own machine. Images, PDF rendering, compression and session
storage are local, and the interface is built with Qt 6 and Kirigami, so it follows the
Plasma colour scheme, icon theme, scaling and screen reader settings.

## Highlights

- **Manual duplex from a simplex feeder** – two passes in, one ordered document out, with a
  calibratable reconstruction profile per scanner.
- **Recovery that respects your time** – every scanned page is journaled before it enters the
  session, so a crash, a paper jam or a closed laptop never loses a pass.
- **Six compression profiles plus a target size search** – see the real size of every
  variant, compare the original with the compressed PDF side by side, and let Dupleo search
  for the sharpest result below a size limit.
- **Page editing** – rotate, reorder, duplicate, delete, insert blanks, and find suspected
  blank pages. Every edit is undoable.
- **Localised** – complete English, Slovenian and German translations, switchable at runtime.
- **Small footprint** – the whole application is a Qt 6 + Kirigami binary. No network
  services, no telemetry.

## Screenshots

| Duplex workflow | Flip the stack |
| --- | --- |
| ![Workflow](docs/screenshots/review.png) | ![Flip](docs/screenshots/flip.png) |
| The page list, the paper preview and the compression panel. | The single instruction that makes manual duplex work. |

| PDF preview | Compare original and compressed |
| --- | --- |
| ![Preview](docs/screenshots/preview.png) | ![Compare](docs/screenshots/compare.png) |
| Inspect any variant before you send it. | Both PDFs at the same page and zoom. |

| Page assignment | Reconstruction order |
| --- | --- |
| ![Assign](docs/screenshots/assign.png) | ![Order](docs/screenshots/order.png) |
| Repair a mismatched pass and insert blanks explicitly. | Calibrate a scanner's feeder order and rotations. |

| Scanner configuration | Saved sessions |
| --- | --- |
| ![Scanner](docs/screenshots/scanner.png) | ![Sessions](docs/screenshots/sessions.png) |
| Discover SANE devices and query their real capabilities. | Recover or delete earlier scans. |

| Settings | German | Slovenian |
| --- | --- | --- |
| ![Settings](docs/screenshots/settings.png) | ![Deutsch](docs/screenshots/review-de.png) | ![Slovenščina](docs/screenshots/review-sl.png) |

## Install

### Debian and Ubuntu package

```bash
sudo apt install ./dupleo_0.2.1_amd64.deb
```

Download the package from the [releases page](https://github.com/Linux-Alex/Duoleo/releases).
It installs the binary, the desktop entry, the icon and the translation catalogs, and
declares the runtime packages Dupleo needs: `sane-utils`, `sane-airscan`, the Kirigami and Qt
Quick QML modules, `xdg-utils` and the Qt SVG and image format plugins.

### AppImage

```bash
chmod +x Dupleo-0.2.1-x86_64.AppImage
./Dupleo-0.2.1-x86_64.AppImage
```

The AppImage carries Qt, Kirigami, the Breeze style and the QML modules with it, so it runs
on distributions that do not package those. `scanimage` is still expected from the system,
because it talks to your scanner drivers.

### Try it without a scanner

```bash
dupleo --demo
```

The sample opens a virtual feeder with five numbered sheets. Press **Start scanning**, then
**Ready to scan backs**, and you get a ten page document with real PDF output.

## Scanning a document

1. Open **Scanner…** in the toolbar, discover the scanners on your local network, and pick a
   device, an ADF source, a colour mode, a resolution and an A4 orientation. Dupleo opens
   this dialog by itself when it starts and no scanner has been configured yet.
2. Load the fronts into the feeder and choose **New manual duplex scan**.
3. Press **Start scanning**. Dupleo reads every sheet.
4. When the flip screen appears, turn the **whole stack over together** and reload it without
   reordering the sheets, then press **Ready to scan backs**.
5. If the two passes have different page counts, Dupleo asks you to resolve it: scan more
   backs, rescan the pass, or open **Assign pages…** and drop the surplus pages or insert
   explicit blanks. No page is silently discarded.
6. Review the result, pick a compression profile, and save the PDF.

Use **Calibrate manual duplex…** the first time you scan with a new backend. Scan two or
three numbered sheets, then choose the order and rotations that make the preview read
1, 2, 3, 4 with every arrow pointing up. Dupleo stores the profile per scanner device, so
later scans are reconstructed correctly from the first page.

## Compression and email

Every profile is rendered from the original scans, so the sizes you see are the sizes you
get.

| Profile | Resolution | Codec |
| --- | --- | --- |
| Original | native | lossless Flate |
| High quality | 250 DPI | JPEG |
| Balanced | 200 DPI | JPEG |
| Email | 150 DPI | JPEG |
| Small file | 120 DPI | JPEG |
| Maximum compression | 96 DPI | JPEG |
| Custom | your choice | Flate, JPEG or CCITT Group 4 |
| Target size | searched | searched |

**Compress to target size…** tries progressively harder settings until the PDF fits under
the limit you set, and never goes below your minimum resolution and JPEG quality. The panel
reports what it actually achieved and whether the target was reached.

The sidebar also estimates the MIME size after base64 encoding and compares it with the
message and attachment limits from **Settings…**, so you know whether a PDF will survive an
email gateway before you attach it. **Compose email with attachment…** saves the selected
variant and hands it to your configured mail client. Dupleo never sends anything itself —
check the draft before you press send.

## Translations

Dupleo ships complete catalogs for:

- **English** (source)
- **Slovenščina**
- **Deutsch**

Pick a language in **Settings…**, or let Dupleo follow the system locale. The switch takes
effect immediately, without a restart.

## Where your data lives

| What | Where |
| --- | --- |
| Settings | `$XDG_CONFIG_HOME/dupleo/` (`~/.config/dupleo/`) |
| Sessions, originals, generated PDFs | `$XDG_STATE_HOME/dupleo/sessions/` (`~/.local/state/dupleo/sessions/`) |
| Exported PDFs | wherever you save them |

Session directories are created with 0700 permissions and every file inside with 0600, so
other users on the machine cannot read your scans. **Saved sessions…** lists them, restores
them, or deletes them with their cached PDFs. Automatic cleanup of finished sessions is
opt-in in **Settings…**.

## Build from source

```bash
./scripts/install-dependencies.sh   # APT, asks for administrator privileges
./scripts/build.sh                  # configure, build, run the tests
./scripts/run-dev.sh --demo
```

Requirements: a C++20 compiler, CMake 3.21+, Qt 6.8 or newer (Core, Gui, Concurrent, Network,
PDF, QML, Quick, QuickControls2, Svg, Test, LinguistTools) and Kirigami 6 for Qt 6, plus
zlib and libtiff development headers.

Install to your home directory and remove it again:

```bash
cmake --install build --prefix "$HOME/.local"
./scripts/uninstall.sh
```

### Tests

```bash
ctest --test-dir build --output-on-failure
```

`dupleo_tests` covers reconstruction, session recovery, SANE parsing, the mock feeder, PDF
encoding, import and email limits. `dupleo_workflow_tests` drives the controller through a
full duplex scan, the editing operations, variant generation, the target size search and a
real PDF export. The SANE integration test uses the `test` backend and never touches a
physical scanner.

### Packaging

```bash
./scripts/package-deb.sh        # build/packages/dupleo_<version>_amd64.deb
./scripts/package-appimage.sh   # build/packages/Dupleo-<version>-x86_64.AppImage
```

The AppImage script stages the install tree with `cmake --install`, fetches `linuxdeploy`
and its Qt plugin into the build tree on first use, bundles the libraries, plugins and QML
modules, and writes a single executable image.

### Screenshots

```bash
./scripts/screenshots.sh
```

The application can render its own screens (`dupleo --capture <file> --capture-stage <stage>`)
without a display server. The script uses that to regenerate everything in
`docs/screenshots/`.

## Project layout

```
src/document/   page model, blank detection, image fitting
src/session/    private session directories, locking, acquisition journal
src/scanner/    SANE adapter, mock feeder, capability parsing
src/pdf/        incremental PDF writer, compression profiles, target size search
src/export/     file copy, MIME estimate, mail client handoff
src/backend/    controller, list models, image provider, PDF preview for QML
src/qml/        Kirigami interface
tests/          core and workflow test suites
packaging/      desktop entry
resources/      icon and translation catalogs
```

More detail on the processing and recovery design is in
[docs/architecture.md](docs/architecture.md); the scanner capabilities measured on the
development machine are in [docs/scanner-investigation.md](docs/scanner-investigation.md).

## License

MIT, see [LICENSE](LICENSE).
