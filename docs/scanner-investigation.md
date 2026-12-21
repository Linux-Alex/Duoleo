# Scanner investigation · 2026-12-21

The x86_64 development machine runs Ubuntu 26.04.1 LTS with KDE Plasma on Wayland.
CMake 4.2.3, GCC 15.2, Qt Widgets/PDF 6.10.2, SANE utilities 1.2.1-debian,
libsane 1.4.0, sane-airscan 0.99.36, HPLIP and Poppler CLI tools were available.
`avahi-browse` was absent. `airscan-discover` supplied local DNS-SD and WSD evidence.

| Probe | Observed result |
|---|---|
| `scanimage -L` | HP DeskJet 5200 series at 192.168.1.153 via `airscan`, `escl`, and `hpaio` |
| `airscan-discover` | eSCL over HTTP on 8080 and HTTPS on 443, WSD advertised on 53048 |
| HTTP GET `/eSCL/ScannerCapabilities` | Model DeskJet Ink Advantage 5200 All-in-One Printer series, eSCL 2.63, platen and simplex ADF |
| HTTP GET `/eSCL/ScannerStatus` | Idle, ADF empty |
| `scanimage -d DEVICE --source ADF -A` | AirScan advertises 75/100/150/200/300/400/600 DPI, Color and Gray. Native eSCL exposes Lineart as well and lists 1200 DPI, which is not listed for the ADF in the firmware XML. |
| ADF geometry | Firmware reports a maximum of 2550 × 4200 units of 1/300 inch (215.9 × 355.6 mm). Feed A4 at 210 × 297 mm and orient the image for the selected PDF layout. |
| ADF firmware modes | RGB24, Grayscale8, BlackAndWhite1. Backend exposure varies. |
| HPLIP option query | Flatbed/ADF, Color/Gray/Lineart, 75–600 DPI. |
| Email | The configured mailto handler is Thunderbird. The installed `xdg-email` supports `--attach`. Client handoff requires a desktop test. |

No physical scan or configuration change was made. WSD was discovered, with physical
ADF operation, paper ejection order and rotation awaiting a prepared-stack test.
