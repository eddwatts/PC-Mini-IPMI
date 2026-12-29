# Shared firmware build, stage and publish

Supported release targets (9 builds, 18 full/app-only manifests):
- PC Stats Display: N/R/C, each normal and flipped.
- EmojiPad: C/R.
- PC Mini IPMI: ESP32-S3 4 MB flash / 2 MB QSPI PSRAM; single-app layout
  ipmi-single-v1. No second published no-PSRAM build, no migration mode.

Existing flasher web assets, catalog and published binaries are retained.
This is a tools-only overlay for the preview.7 website; it expects the
existing catalog to have the above board sets and version fields.

## Requirements

Windows PowerShell, Python 3, esptool (use the same Python interpreter as the
build script), Git; pinned Arduino-ESP32 3.3.12 for IPMI, and PlatformIO for
display projects. The resolver checks PATH and the usual PlatformIO virtual
environment. Specify -Pio/-PlatformIO or -ArduinoCli if needed. A current
working release checkout for each project is required. Never publish a
local Mini IPMI build containing personal credentials or experimental output
control defaults. Review source changes before releasing.

The Display overlay adds its own factory_inputs PlatformIO target, capturing
the actual upload segments for that environment. EmojiPad already has this
target. Both are cleaned and rebuilt for a release. The IPMI builder uses a
fresh private build directory and requires build.options.json, the exact
single-app partition table and the expected QSPI PSRAM target.

## Usage (PowerShell)

From ESP32-Web-Flasher:

```powershell
.\Build-All-WebFirmware.ps1
.\Build-All-WebFirmware.ps1 -Projects stats,emoji
.\Build-All-WebFirmware.ps1 -WebFlash
.\Build-All-WebFirmware.ps1 -WebFlash -Publish
.\Build-All-WebFirmware.ps1 -Projects mini -WebFlash -Publish
```

No switches: build an **offline preview**, normally
WebFlasher-Build-Preview-<timestamp>/site-preview outside the checkout. Select
an alternative fresh -Output path if desired. Only the selected freshly built
firmware is in that preview. An offline preview is not ready for deployment;
you can host it locally to test. Its sibling SHA256SUMS.txt records the
catalog and all staged file hashes.

-WebFlash: validate all required variants, then copy only their firmware
directories and updated catalog entries into the local Git working tree.
Other projects' binaries and entries are kept. It performs no git add,
commit or push. The old retired IPMI directories are removed if present
only when the mini project is selected. Local staged release directories
contain full.bin/full.json plus update.bin/update.json (display and EmojiPad)
or app.bin/update.json (IPMI).

-WebFlash -Publish: additionally stages ONLY those exact firmware paths and
catalog.json, checks the Git blob bytes (rejects LFS pointers), commits, and
pushes origin/main. It never pushes the individual device repos. Do not
combine -Publish alone. No implicit pull, force-push or branch switch.
GitHub Pages deployment can take time and is not monitored by this command.

-PackageOnly: offline preview only; use the existing project factory-inputs
directories. Mini requires -MiniBuildDir pointing to the complete verified
Arduino output from a prior local build. This deliberately cannot be used
with -WebFlash or -Publish. The former standalone manual manifest generator
is retired to prevent single-variant/single-mode publishing by mistake.

## Source versions

- EmojiPad: EMOJIPAD_BASE_VERSION in firmware-source/firmware/include/firmware_build.h.
- Mini IPMI: FIRMWARE_VERSION in firmware/MiniIPMIMatter/Config.h.
- PC Stats Display: firmware/web-release.version. Bump this file for a new
  release, including preview suffix; its numeric base must match the version
  comment at the top of firmware/src/main.cpp. It starts at 0.6.3-preview.1
  to preserve the existing catalog version.

The catalog is updated automatically from these sources. Bump the source
version when the firmware changes; don't manually edit the website's version
to guess it.

## Safety and test workflow

Commit the tools update to the Web Flasher repository first. Staging requires
a clean Git checkout at the exact repo root. Auto publish further requires
main tracking origin/main at the current remote tip, with origin's sole fetch
and push URLs referring to eddwatts/ESP32-Web-Flasher. If behind/ahead, review
and synchronise yourself. No unrelated or ignored files in affected release
paths can be overwritten. A temporary sibling lock prevents simultaneous
runs. If a process crashes abruptly, verify no release process is running
and review any sibling webflash-rollback-* backup before removing its lock.
Ordinary copy failure restores original files. Hard process termination or
power loss may need manual recovery; never commit a partially written tree.

The script compares ESP32-S3 images, segment checksums and image SHA where
present, expected partition layout, app segment offsets, merged/app-only
match, release versions/board markers where present, and SHA256 per file.
It refuses custom IPMI credentials and requires blank data partition space.
The display has no embedded semantic version marker; its release pin and
fresh selected PlatformIO environment establish the label. The web flasher
still uses its existing runtime safety checks. Mini IPMI Update verifies its
installed single-app layout before writing. Display/EmojiPad Update is only
for a matching existing project/hardware/partition layout; it is not a
conversion tool. Full images are padded to the entire 4 MiB flash. Treat Full flash as destructive: it can erase existing settings, pairing, logs and files.

Use -WebFlash first for hardware testing. Then inspect git status and the
catalog/manifests, and after testing commit/push the exact selected release
paths yourself (the first staging-only run intentionally leaves them
uncommitted). Alternatively, use -WebFlash -Publish from a clean checkout
for subsequent approved builds. If a push fails after a commit, your new
commit remains local; check git status and resolve it rather than rebuilding
over it. Do not publish any partial binaries. Recheck the actual Pages site
after deployment.

Portable tests (no real firmware):
```powershell
py -B .\tests\test_web_release.py
node .\flasher-tests.mjs
node .\flasher-ui-tests.mjs
```

The Python tests use synthetic ESP image fixtures and isolated temporary
local Git repositories. The real Windows compile, native PowerShell and
physical flash operations require testing with your installed tools/boards.
