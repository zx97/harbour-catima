# Publishing

Ready-to-paste material for the stores, so a release is a five-minute job.

## Current state

| Item | Where |
|---|---|
| Source | https://github.com/zx97/harbour-catima (mirror: https://gitlab.com/ooo.manu.ooo/harbour-catima) |
| Release | https://github.com/zx97/harbour-catima/releases/tag/v1.0.0 |
| Package | `harbour-catima-1.0.0-1.aarch64.rpm` (205 kB), `…-1.src.rpm` |
| Device check | Sailjail launch, camera scan, 18-card migration, export/import in `~/Downloads`: pass |

Rebuild with `scripts/build-rpm.sh` after bumping `Version:` in
`rpm/harbour-catima.spec` and tagging `v<version>`.

## OpenRepos

Upload the aarch64 RPM (the source RPM is optional but makes it rebuildable).
Storeman shows the package as soon as the upload is validated. The listing
carries no screenshots: the description and the icon are enough.

### Fields

| Field | Value |
|---|---|
| Application name | `Catima` |
| Package name | `harbour-catima` |
| Summary | Native Sailfish OS wallet for loyalty cards, compatible with Catima on Android |
| Category | Utilities |
| Tags | loyalty cards, barcode, qr code, wallet, catima, supermarket |
| Homepage | https://github.com/zx97/harbour-catima |
| Source code | https://github.com/zx97/harbour-catima |
| Licence | GPL-3.0-or-later |
| Changelog | `1.0.0 — first release: cards, 13 barcode formats, camera scan, groups, per-card logos, Catima import/export (ZIP, CSV, AES-256 ZIP, Catima.db, sharing links), five languages, Sailjail sandbox.` |

### Description

```markdown
A native Sailfish OS wallet for store loyalty and membership cards. It shows
the barcode at the till, and can add a card by scanning a barcode with the
camera or by reading one from a picture.

It interoperates with Catima on Android: same database schema, same ZIP export,
same sharing links. Import accepts a Catima export archive (optionally
password-protected), a bare catima.csv, a Catima.db copied from the phone, or a
catima.app share link; export produces an archive Catima can read back.

* Barcodes: Aztec, Codabar, Code 39, Code 93, Code 128, Data Matrix, EAN-8,
  EAN-13, ITF, PDF417, QR Code, UPC-A, UPC-E.
* Groups, star, archive, balance, validity dates, card colour, front and back
  pictures, and a logo downloaded from a web link.
* German, French, Italian, Spanish and Polish interface.
* Runs in the Sailjail sandbox with only Camera, Internet and UserDirs.
* Cards never leave the phone; the only network access is the logo link you
  choose to download.

This is an independent implementation, not published by the Catima project.
```

### Optional: package signature

Storeman displays whether a package is signed. To sign with your own key:

```sh
gpg --quick-generate-key "Manuel FLURY <zx97@users.noreply.github.com>" rsa3072 sign never
rpm --define "_gpg_name zx97@users.noreply.github.com" --addsign harbour-catima-*.rpm
```

## Jolla Store (Harbour)

Done already:

- `[X-Sailjail]` profile with `Camera;Internet;UserDirs`, no
  `X-Nemo-Sandboxing=Disabled`;
- data in `~/.local/share/org.catima.sailfish/catima`, migrated from the old
  location;
- spec with a real `URL`/`Source0`, `Requires: zxing-cpp`,
  `BuildRequires: pkgconfig(Qt5Network)`, `%license`, changelog;
- `desktop-file-validate` clean, five languages, GPL-3.0-or-later.

Still to do in Harbour:

1. Create the app in https://harbour.jolla.com and link the GitHub repository.
2. Build through the reciprocal OBS project (the SDK `sfdk build` runs the RPM
   validator automatically — expect it to pass, but run it once).
3. Provide the store listing: name, summary, description (reuse the text
   above), category, changelog, privacy statement.
4. Answer the QA round.

The store name should make the independence obvious, for example
**Catima for Sailfish**, with "independent implementation" in the description.

## Chum

Chum builds from source on OBS for every Sailfish release, which avoids
rebuilding RPMs by hand. Create a package in the `sailfishos:chum:testing`
project pointing at the GitHub tag, reusing `rpm/harbour-catima.spec`
(`_service` with `tar_scm` or a plain `Source0` URL). Useful as a second,
auto-rebuilt channel next to OpenRepos.

## Upstream: Catima on Android

Catima is an Android application (Java/Kotlin, Gradle, Room). Sailfish OS
already runs its APK through AppSupport, so there is no "Sailfish target" to
add to that repository; a native client is necessarily a separate codebase.
GPL-3.0-or-later allows this port without asking.

What is worth proposing to the CatimaLoyalty maintainers, in order of
acceptance odds:

1. A line under "Other platforms" in their README or on catima.app.
2. Documentation of the formats that are not written down anywhere: the
   encrypted ZIP scheme (PBKDF2-HMAC-SHA1, AES-CTR little-endian, HMAC-SHA1
   over the payload), the two CSV layouts, the suffix-expanded `fts` table,
   and the `card_<id>_<front|back|icon>.png` image naming.
3. Synthetic fixtures for their import tests: plain and encrypted ZIP, CSV v1
   and v2, schema v10 and v20 databases.

Their `CONTRIBUTING.md` asks for small, tested changes and explicitly
discourages LLM-generated code as-is, and translations go through Weblate —
so documentation and fixtures are the contributions that will be welcome.
