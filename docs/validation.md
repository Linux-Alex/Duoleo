# Development milestones and validation

| Milestone | Main files | Verified |
|---|---|---|
| 1. Scanner investigation | `docs/scanner-investigation.md` | Read-only eSCL capabilities and status, local discovery, SANE source and option queries for the HP DeskJet Ink Advantage 5200. The device advertises eSCL and WSD. |
| 2. Application foundation | `CMakeLists.txt`, `src/main.cpp`, `src/session/`, `src/scanner/scanner.cpp` | Qt build, generated mock pages, cancellation, private session storage and restoration. |
| 3. Scanning | `src/scanner/sane.cpp`, `src/ui/scanner_dialog.cpp` | The SANE virtual ADF transferred ten pages, stopped when empty and supported cancellation. Dupleo queried capabilities through the discovered AirScan, native eSCL and HPLIP devices. |
| 4. Manual duplex | `src/document/`, `src/ui/window.cpp`, `src/ui/workflow.cpp`, `tests/workflow.cpp` | Mock front and back passes, reversal and rotations, mismatch rejection, blank pairing, thumbnail and preview workflow, page reordering, deletion, duplication, undo and redo. |
| 5. PDF processing | `src/pdf/`, `src/ui/compression.cpp`, `tests/core.cpp` | Qt PDF rendered A4 landscape output, monochrome Flate and CCITT Group 4. Tests checked 500-page A4 portrait output, all standard profiles, exact byte counts, size targets that can and cannot be reached, caching, cancellation, and Unicode import paths. |
| 6. Export and packaging | `packaging/`, `resources/`, `scripts/`, `README.md`, `LICENSE` | Both CTest suites passed, including named PDF export through the GUI and Thunderbird/xdg-email command argument checks. CPack produced the AMD64 package, desktop-file validation passed, APT accepted the package in simulation, and isolated CMake installation and uninstallation passed. The extracted executable started with Qt's Wayland and XCB platforms. |

The scanner was idle with its feeder empty during investigation. Physical acquisition,
paper jams and rotation/ejection calibration still need a prepared stack. The Thunderbird
mailto handler and xdg-email attachment support were identified locally. Live attachment
handoff and delivery were not exercised. Slovenian and German have starter catalogs
with English fallback for untranslated strings.
