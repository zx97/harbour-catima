# Changelog

All notable changes to this project are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and the project adheres to [Semantic Versioning](https://semver.org/).

## [1.0.0] - 2026-12-01

First public release.

### Added

- Card wallet: store, card number, note, balance, validity dates, colour,
  groups, star and archive.
- Barcode display and rendering for Aztec, Codabar, Code 39, Code 93,
  Code 128, Data Matrix, EAN-8, EAN-13, ITF, PDF417, QR Code, UPC-A and
  UPC-E, with a fullscreen view for the till.
- Live camera scanning and barcode decoding from a picture, including
  inverted and rotated codes.
- Catima interoperability: read and write `Catima.db` (schema version 20),
  import and export the `catima.csv` + pictures ZIP, import bare CSV v1 and
  v2, import password-protected (AES-256) archives, and import/generate
  `catima.app/share#…` links.
- Per-card logo downloaded from a web link and resized to a 256x256 PNG.
- Front and back card pictures, kept in Catima's `card_<id>_<side>.png`
  layout so they travel with the archive.
- German, French, Italian, Spanish and Polish interface translations.
- Runs inside the Sailjail sandbox with only Camera, Internet and UserDirs
  permissions, and migrates data from the previous unsandboxed location.
- Optional "keep the screen on" while a card is displayed.

### Known limitations

- The Bluetooth client for Catima's Wear OS companion app is not implemented.
- The phone-to-phone sync server is not implemented (upstream `Sync` is empty).
