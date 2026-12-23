# Changelog

## 0.2.1

- The AppImage no longer aborts on Wayland: the Wayland EGL buffer integration and the
  SVG icon engine are bundled with it now.
- The landing page cards invert their icon and label colours on hover instead of painting
  them in the same colour as the background.
- The preview only draws a paper sheet when a page exists, so the "Blank page" hint no
  longer sits on top of the placeholder message while scanning the front sides.
- The zoom controls sit in their own panel at the bottom of the preview, clear of the
  scroll bars.
- The everyday actions (start scanning, new scan, import, scanner settings, save PDF) are
  in the toolbar. The drawer keeps calibration, saved sessions, settings, about and quit.
- A first run without a configured scanner opens the scanner setup, and the landing page
  keeps explaining what is missing until a device is set up.
- Confirmation and calibration dialogs are limited to a readable width.

## 0.2.0

- The interface is a Kirigami application: a landing page, a duplex workflow page with the
  page list, the paper preview and the compression panel, and overlay sheets for scanner
  setup, saved sessions, page assignment, reconstruction order, target size, custom
  profiles, preview, rename and settings.
- Compression variants are previewed and compared in the process, page by page and with
  zoom, without the Qt Quick PDF module.
- Complete Slovenian and German catalogs, switchable at runtime without a restart.
- Session creation and the whole core library report translatable errors.
- "Compress to target size" reports what it reached, and saving warns when the target was
  not met.
- AppImage packaging next to the Debian package, plus a screenshot generator built on the
  new `--capture` option.

## 0.1.0

- Initial Qt 6 release for Linux desktop.
- SANE network scanner discovery and ADF acquisition with a virtual demo feeder.
- Manual duplex scanning, calibration, mismatched-pass recovery, page editing and session recovery.
- Local PDF generation, compression profiles, target-size trials, comparison preview and email attachment handoff.
- CMake builds, automated tests, desktop launcher and Debian packaging.
