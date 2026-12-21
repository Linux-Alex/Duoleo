# Dupleo architecture

## Acquisition

`ScannerBackend` accepts a scan request and publishes complete disk-backed pages. The mock
backend generates numbered images or accepts fixture images. The SANE adapter uses
`scanimage` through QProcess with argument lists and a fixed locale. Capability queries set
options without acquiring pages. Discovery associates the network device list with the
configured local IP. On the HP scanner, AirScan is the preferred initial choice when offered.

SANE acquires A4 with a physical scan area of 210 × 297 mm. Dupleo applies the document orientation later. The adapter keeps SANE's PNM data without lossy recompression. Each batch
runs in a private directory. Completed pages are moved into the session, while partial
pages are left out of the document. Cancellation sends SIGINT to request backend cleanup,
with a bounded wait before terminating the child. Linux parent-death handling also stops
the child if Dupleo exits unexpectedly.

## Document and recovery

The document model stores immutable source filenames and page metadata. Reconstruction
reverses and rotates each pass independently before interleaving. An unequal count
requires a decision in the assignment view. User edits create undo/redo snapshots of
page metadata. Session metadata is written with QSaveFile and protected by a per-session
lock. Acquisition receipts bridge the interval between a source image being committed and
its entry in session metadata. In-progress passes and committed pages are offered for
recovery. A partial image still being transferred when the process terminates can require
rescanning.

Full-resolution processing is page-at-a-time. Preview and thumbnail work use a separate
thread pool, with a bounded thumbnail cache and one full preview request in flight.
Worker jobs report progress through queued Qt callbacks. Storage is checked before job
start and while scanning.

## PDF export and compression

The PDF writer emits each A4 page incrementally and fits the raster image into the
physical page with a proportional transform. Original export uses lossless Flate with
a row predictor. Smaller profiles re-render from the original page sources and use JPEG
downsampling without upscaling. The custom profile also supports lossless Flate and
CCITT Group 4 for black-and-white pages. The application does not use lossy JBIG2.

Target compression searches a bounded set of resolution and quality settings, retaining
colour until configured alternatives are needed. It reports the smallest result it
generated when the target is unreachable within the requested parameters. Exact file
sizes come from committed PDF files. A document signature and encoding settings identify
cached variants. Preview and comparison use Qt PDF. PDF imports are flattened at up to
300 DPI, with a 6000-pixel edge limit for large source pages.

MIME estimation accounts for base64 expansion and CRLF line breaks after every 76 characters.
The email indicator tests both the raw attachment limit and the encoded total-message budget.
Sending remains an action in the user's email client. Dupleo saves the PDF first to a
user-selected directory. It hands Thunderbird a percent-encoded local file URI and uses
xdg-email for other clients. [Thunderbird compose attachment syntax](https://bugzilla.mozilla.org/show_bug.cgi?id=2023482)

Project files and configuration can be installed from the Debian package without installing
or changing scanner firmware, daemon settings or network configuration. Apply distribution
security updates for Qt PDF, SANE, libtiff and the other image format libraries.
