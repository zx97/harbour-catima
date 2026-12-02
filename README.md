# harbour-catima

A native Sailfish OS application that stores loyalty and membership cards on
the phone, shows their barcode at the till, and can add a card by scanning a
barcode or reading it from a photo.

It is an independent implementation, designed to interoperate with
[Catima](https://catima.app/) on Android: same database schema, same export
format, same sharing links.

## Features

| Feature | Status |
|---|---|
| Card CRUD (store, number, note, balance, dates, colour, groups) | done |
| Barcode display: Aztec, Codabar, Code 39/93/128, Data Matrix, EAN-8/13, ITF, PDF417, QR Code, UPC-A/E | done |
| Live camera scanning (all formats, inverted codes, rotation) | done |
| Decode a barcode from a photo or screenshot | done |
| Catima ZIP export/import (`catima.csv` + pictures) | done |
| Password-protected Catima ZIP import (AES-256, password prompt) | done |
| Bare Catima CSV v1 and v2 import | done |
| Catima `Catima.db` import, including migration of old schemas | done |
| `catima.app/share#…` link import and generation | done |
| Groups | done |
| Card pictures (front/back) | done |
| Logo per card, downloaded from a web link and resized to 256x256 | done |
| Keep the screen on while a barcode is displayed | done |
| Runs sandboxed (Sailjail): Camera, Internet, UserDirs only | done |
| Phone-to-phone sync server | not implemented (upstream `Sync` is empty) |
| Bluetooth client for Catima's Wear OS server | not implemented (protocol documented, next step) |

## Languages

The interface follows the system language. English is the source language;
German, French, Italian, Spanish and Polish translations are included
(`translations/*.ts`, compiled to `.qm` at build time). `CATIMA_LANG=fr` can
force a language for testing.

## Installation

The application is packaged as `harbour-catima`. It needs Sailfish OS 4.5 or
newer, `zxing-cpp` (shipped by Sailfish, used by the camera's QR reader) and
`libkeepalive` (which provides the `Nemo.KeepAlive` QML module).

```sh
sfdk config target=SailfishOS-5.0.0.43-aarch64
sfdk build
sfdk deploy
```

Without the SDK, see [BUILDING.md](BUILDING.md). To build the RPM with
`rpmbuild`, run `scripts/build-rpm.sh`.

## Data location

The application is sandboxed with Sailjail, so its data lives in the directory
granted to it by the sandbox:

```
~/.local/share/org.catima.sailfish/catima/Catima.db            SQLite, Catima schema v20
~/.local/share/org.catima.sailfish/catima/images/card_<id>_<side>.png
~/.local/share/org.catima.sailfish/catima/images/card_<id>_icon.url
~/.config/org.catima.sailfish/catima/catima.conf               settings
```

On the first start after the switch to Sailjail, data found in the previous
location (`~/.local/share/harbour-catima`) is copied once, pictures included.

The database can be copied to `Catima.db` on Android and opened by Catima
directly. The safest transfer is still the ZIP archive from the
*Import / export* page.

## Tested on a real device

On a Jolla Phone 2026 running Sailfish OS 5.2.0.22 (aarch64):

- 74 in-app integration checks (database, FTS, groups, images, the 13
  barcode formats rendered and decoded in the app, ZIP export/import,
  cross-database transfer, Catima CSV v1/v2, legacy `Catima.db` import,
  in-app schema migration, sharing URLs, settings): **all pass**;
- camera-frame filter tested with synthetic RGB32, BGRA32, YUV420P, NV12,
  NV21, YUYV and UYVY frames, plus an inverted image: **all pass**;
- every page (list, card, edit, scan, groups, import/export, settings,
  about) loads through the real page stack;
- a barcode was scanned with the camera, turned into a card and the card
  deleted, all inside the Sailjail sandbox;
- under Sailjail, `tests/manual/sandbox.qml` reports the sandboxed data
  directory, the 18 cards, three cameras, an export to `~/Downloads` and its
  re-import: all pass;
- a wallet created before the sandbox switch (18 cards, 4 groups, 3 logos) was
  migrated to `~/.local/share/org.catima.sailfish/catima` without loss.

## Privacy

Cards never leave the phone. The only network request the application makes is
the download of a card logo, and only when you paste a link and press
*Download*; the picture is fetched from that address and stored locally. There
is no telemetry, no account and no server of ours.

## Tests

Host-side tests cover the database layer, CSV/ZIP interoperability, sharing
URLs, schema migration and barcode encoding/decoding:

```sh
./scripts/run-host-tests.sh
```

## Publishing

OpenRepos, Jolla Store and Chum checklists, with the store listing text ready
to paste: [PUBLISHING.md](PUBLISHING.md).

## Licence

GPL-3.0-or-later. Catima is a separate project by the CatimaLoyalty
contributors, also GPL-3.0-or-later. Barcode encoding and decoding use
[zxing-cpp](https://github.com/zxing-cpp/zxing-cpp) (Apache-2.0).
