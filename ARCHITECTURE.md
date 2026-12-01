# Architecture

## Overview

The application is one Sailfish binary and one QML tree. All persistent state
lives in SQLite; all barcode work goes through the system `zxing-cpp`.

```mermaid
flowchart LR
    subgraph QML["QML / Silica"]
        L[CardListPage]
        V[CardPage]
        E[CardEditPage]
        S[ScanPage]
        G[GroupsPage]
        X[ImportExportPage]
        P[SettingsPage]
        VIEW[BarcodeView]
    end

    subgraph CPP["C++"]
        DB[(CardDatabase)]
        IO[CatimaIO]
        CODEC[BarcodeCodec]
        FILT[BarcodeFilter]
        RND[BarcodeRenderer]
        DEC[BarcodeDecoder]
        IMG[ImageFetcher]
    end

    L --> DB
    V --> DB
    V --> VIEW --> RND
    E --> DB
    E --> IMG
    IMG --> DB
    G --> DB
    X --> IO
    S --> FILT
    S --> DEC
    X --> DB
    IO --> DB
    RND --> CODEC
    FILT --> CODEC
    DEC --> CODEC
    CODEC --> ZX[zxing-cpp]
    FILT --> CAM[QCamera / VideoOutput]
```

`CardDatabase`, `CatimaIO`, `ImageFetcher`, `BarcodeDecoder`, `BarcodeRenderer`
and `AppSettings` are QML context properties. `BarcodeFilter` is a QML type registered under `harbour.catima 1.0`;
`BarcodeRenderer` is a context property and `qml/components/BarcodeView.qml`
wraps it in an `Image` item.

## Storage

The schema is Catima's schema, version 20. Keeping it identical means a
`Catima.db` copied from Android opens without conversion, and a database
produced here can be copied back.

```mermaid
erDiagram
    cards {
        INTEGER _id PK
        TEXT store
        TEXT note
        INTEGER validfrom
        INTEGER expiry
        TEXT balance
        TEXT balancetype
        INTEGER headercolor
        TEXT cardid
        TEXT barcodeid
        TEXT barcodetype
        TEXT barcodeencoding
        INTEGER starstatus
        INTEGER lastused
        INTEGER zoomlevel
        INTEGER zoomlevelwidth
        INTEGER archive
    }
    groups {
        TEXT _id PK
        INTEGER orderId
    }
    cardsGroups {
        INTEGER cardId PK
        TEXT groupId PK
    }
    cards ||--o{ cardsGroups : "is in"
    groups ||--o{ cardsGroups : "contains"
```

Two details matter for interoperability:

- `balance` is `TEXT`, not `REAL`, so a decimal value is preserved exactly.
- the `fts` virtual table is not a cache of raw text: Catima stores every
  *suffix* of every word. The same expansion is reproduced in
  `expandedSearchText()` so Catima's search keeps working on a database
  written here.

Images are not in the database. They use Catima's naming convention
(`card_<id>_front.png`, `_back`, `_icon`) in the application's data directory.

### Sandboxed storage

The application runs in the Sailjail sandbox, which only grants write access to
a fixed set of paths derived from the desktop file:

```mermaid
flowchart LR
    D["harbour-catima.desktop"]
    D -->|OrganizationName=org.catima.sailfish<br/>ApplicationName=catima| P1["~/.local/share/org.catima.sailfish/catima"]
    D --> P2["~/.config/org.catima.sailfish/catima"]
    D --> P3["~/.cache/org.catima.sailfish/catima"]
    D -->|Permissions=Camera;Internet;UserDirs| U["Documents, Downloads, Pictures, ..."]
```

`libsailfishapp` takes the organisation and application names from the desktop
file; `main.cpp` sets the same two values explicitly so the paths cannot drift
away from the `[X-Sailjail]` section. `QStandardPaths::AppDataLocation` and
`AppConfigLocation` therefore resolve to exactly the directories the sandbox
grants. Settings are written to an explicit file for the
same reason: `QSettings()` with default arguments would target a path the
sandbox does not grant.

Data from versions that predate the sandbox lives in
`~/.local/share/harbour-catima`. `CardDatabase::migrateLegacyData()` copies it
once (database, `-wal`/`-shm` side files and every picture) when the old
directory is readable, then writes a `.legacy-migration` marker. Inside the
sandbox the old directory is invisible, so a fresh installation simply starts
empty.

The `_icon` picture is the card's logo: it is downloaded from a link the user
pastes in the edit page, and it travels with a Catima ZIP export like the
other pictures. `ImageFetcher` decodes the download, keeps the aspect ratio,
pads it onto a transparent 256x256 canvas and writes it as PNG. The source link
is kept in `images/card_<id>_icon.url`, a plain text sidecar that Catima
ignores, so the database schema stays untouched and a copy to Android remains
valid.

```mermaid
flowchart LR
    U[Logo link pasted in CardEditPage] --> F[ImageFetcher]
    F -->|QNetworkAccessManager| W[Web server]
    W -->|bytes, max 8 MB / 20 s| F
    F -->|QImageReader, downscale| C[256x256 ARGB canvas]
    C -->|PNG| D[(images/card_id_icon.png)]
    F -->|sidecar| U2[(images/card_id_icon.url)]
    D --> L[List thumbnail]
    D --> H[CardPage header]
```

### Schema migration

A Catima database older than version 20 is migrated at startup: the cards
table is rebuilt against the current definition, missing columns get their
Catima defaults, `barcodetype = ''` becomes `NULL`, `barcodeencoding` becomes
`ISO-8859-1`, and the search index is rebuilt. This is equivalent to Catima's
own migrations 10 and 20.

## Import / export

```mermaid
sequenceDiagram
    participant U as User
    participant Q as ImportExportPage
    participant IO as CatimaIO
    participant Z as ZipArchive
    participant DB as CardDatabase

    U->>Q: choose a file
    Q->>IO: importFile(path)
    IO->>IO: sniff magic bytes
    alt ZIP
        IO->>Z: read entries
        Z-->>IO: catima.csv + card_*.png
        IO->>IO: parse CSV v1/v2
    else SQLite
        IO->>DB: read source connection (read-only)
    else CSV
        IO->>IO: parse CSV
    end
    IO->>DB: mergeImport(cards, groups, links)
    DB-->>IO: id map old→new
    IO->>DB: setImageData(newId, side, png)
    IO-->>Q: importFinished(ok, message)
```

`mergeImport()` follows Catima's deduplication rule: an incoming card whose
id already exists and whose fields are identical maps to the existing id; an
incoming card with the same id but different content is inserted under a new
id; group links are remapped through the id map.

ZIP reading goes through the central directory, so archives that use data
descriptors (Java's `ZipOutputStream`) are handled. Writing uses known sizes;
images and CSV are deflated when that reduces their size.

Catima can encrypt its export with a password. Those archives use WinZip
AES-256: PBKDF2-HMAC-SHA1 (1000 iterations), AES-CTR with a little-endian
counter, and an HMAC-SHA1 authentication code. `ZipArchive` decrypts them
after the user types the password in the import dialog; a wrong password
reopens the dialog. Only AES is supported (Catima's exporter uses AES, not
ZipCrypto).

### Sharing links

Catima 2.0 links put the parameters in the fragment, URL-encoded twice:

```
https://catima.app/share#store%3DGrocery%2BStore%26note%3D...%26cardid%3Ddhd
```

Parsing is done in two passes: percent-decode the whole fragment, split on
`&`, then form-decode each value (`+` becomes a space). The legacy query form
(`?store=…`) is parsed too. Generation uses the same layout, with
`QUrl::toPercentEncoding` in place of Java's `URLEncoder`; spaces become
`%20` instead of `+`, which Catima's `URLDecoder` accepts.

## Barcode pipeline

```mermaid
flowchart TD
    F[QVideoFrame] --> M{map ReadOnly}
    M -->|RGB/BGRA| I[QImage]
    M -->|YUV420/NV12/NV21| Y[Y plane → Grayscale8]
    M -->|YUYV/UYVY| P[extract Y bytes]
    I --> D[downscale to 1280 px]
    Y --> D
    P --> D
    D --> R[ZXing::ReadBarcodes<br/>Any, TryHarder, TryRotate, TryInvert]
    R -->|hit| Q[queued invoke to GUI thread]
    Q --> S[BarcodeFilter.barcodeDetected]
```

The filter runs on Qt's video thread. It is throttled to one decode every
300 ms, and only the first result is reported. The GUI thread never touches
the frame.

Encoding follows Catima's choices:

- ISO-8859-1 input is encoded without an ECI marker. `CreateBarcodeFromText`
  does this automatically; forcing a character-set hint is what Catima had to
  avoid because some retail scanners reject ECI.
- Render sizes: the QML item up-scales by an integer factor when possible
  (nearest neighbour, so module edges stay sharp) and only smooth-scales when
  the code is larger than the view.
- Codabar: zint requires start/stop guards. The printer adds `A` on both
  sides when absent, and the decoder strips a leading and trailing `A`–`D`, as
  ZXing does on Android.
- EAN-8: zint takes the seven payload digits and computes the check digit, so
  an eight-digit user value is validated and trimmed.

## Threading

| Work | Thread |
|---|---|
| SQLite, CSV, ZIP, file import | GUI thread (small, synchronous) |
| Camera frame conversion and decoding | Qt video thread (`QVideoFilterRunnable`) |
| Barcode rendering | GUI thread, PNG cached per (value, format, size) in `~/.cache/harbour-catima` |
| Photo decoding | GUI thread (only when the user asks) |

A 1 MB image import or a 300-card export can take a fraction of a second; the
UI is blocked during that time. If this becomes a problem, `CatimaIO` can be
moved to a worker object without changing its interface.

## Navigation

```mermaid
flowchart LR
    A[CardListPage] -->|tap a card| B[CardPage]
    A -->|Add| E[CardEditPage]
    A -->|Scan| S[ScanPage]
    S -->|live hit / photo / manual| E
    B -->|Edit| E
    B -->|Groups| GR[CardGroupsPage]
    A -->|Groups (long press)| GR
    B -->|picture| I[ImagePage]
    A --> G[GroupsPage]
    A --> X[ImportExportPage]
    A --> P[SettingsPage]
    A --> H[AboutPage]
```

`ScanPage` receives a `scanCallback` function through `pageStack.push()`. It
pops itself *before* invoking the callback, so a callback that pushes the edit
page lands on top of the list, not of the scanner.

## Why no Wear OS / Sync server client yet

The `Sync/` repository in this workspace contains only a README: the server
protocol is not available. Catima's Wear OS protocol *is* documented and
implemented in this workspace's `Android/` checkout:

- RFCOMM service UUID `e5b4f020-3a7e-4b6d-9f2c-1a8c5d3e7f90`;
- text commands `/VERSIONS`, `/V1/CARDS_REQUEST_PAGE/<n>`;
- a `TOKEN: <base64>` line after each command;
- JSON pages of ten cards.

A future `BluetoothCardSource` can implement the same client over BlueZ
RFCOMM, turning the phone running Catima into the source and this app into the
consumer. That is the natural next step for phone-to-phone sync.

## Privacy

Everything is local. There is no network code, no analytics, no crash
reporter, and no account. Sharing a card produces a URL that the user copies
or sends through another application; the parameters live in the fragment, so
they are not sent to `catima.app` even if the link is opened in a browser.
