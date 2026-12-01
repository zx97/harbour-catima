# Building

Two builds: the host tests (any Linux with Qt 6) and the Sailfish package
(Sailfish SDK, OBS, or a device with the toolchain).

## 1. Host tests

Requirements: Qt 6 Core/Gui/Sql, `qmake6`, `make`, `zlib-devel`, `openssl-devel`, `g++`.

```sh
./scripts/run-host-tests.sh
```

This runs:

- `tests/tests.pro` — SQLite schema, CRUD, groups, FTS search, schema
  migration, images, ZIP round-trip, Catima CSV v1/v2 import, `Catima.db`
  import, sharing URL parsing/generation;
- `tests/barcode_tests.pro` — encode and decode all thirteen formats, rotation,
  inverted colours, file decoding.

The barcode tests need zxing-cpp. Sailfish ships it, but a Fedora host does
not. Build zxing-cpp once into a prefix and point the variable at it:

```sh
git clone --depth 1 --branch v2.3.0 https://github.com/zxing-cpp/zxing-cpp
cd zxing-cpp
git submodule update --init --depth 1
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DZXING_EXPERIMENTAL_API=ON -DZXING_WRITERS=BOTH \
      -DBUILD_SHARED_LIBS=ON -DCMAKE_INSTALL_PREFIX="$PWD/install"
cmake --build build -j"$(nproc)"
cmake --install build
ZXING_PREFIX="$PWD/install" /path/to/harbour-catima/scripts/run-host-tests.sh
```

`-DZXING_WRITERS=BOTH` is needed because the application uses the modern
`CreateBarcodeFromText`/`WriteBarcodeToImage` API and the local test also
compiles against it.

## 2. Sailfish SDK

```sh
# Compile the translations once (the spec also runs this)
lrelease translations/*.ts

sfdk config target=SailfishOS-5.0.0.43-aarch64   # or your installed target
cd harbour-catima
sfdk build
sfdk deploy
```

The spec builds nothing by hand: `%qmake5` and `%make_build` use
`harbour-catima.pro`. Runtime dependencies are resolved by the spec.

Requirements checked at build time:

- `pkgconfig(zxing)` — the Qt wrapper used by the camera's QR reader;
- `pkgconfig(Qt5Multimedia)`, `pkgconfig(Qt5Qml)`, `pkgconfig(Qt5Sql)`;
- `zlib-devel`, `openssl-devel` (WinZip AES import).

## 3. RPM by hand (no SDK)

`scripts/build-rpm.sh` builds the source tarball the way GitHub does (a single
`harbour-catima-<version>/` directory at the root) and runs `rpmbuild`:

```sh
# once: pkcon install rpm-build rpmdevtools (as root)
./scripts/build-rpm.sh              # writes ~/rpmbuild/RPMS/<arch>/
```

On a Sailfish SDK or an OBS project with the Sailfish target, `sfdk build` is
preferred: it builds in a clean chroot and runs the Harbour validator.

## 4. What has and has not been verified

Verified on the development host (Fedora, Qt 6.11, zxing-cpp 2.3.0):

```sh
./scripts/run-host-tests.sh
# ALL TESTS PASSED
# BARCODE TESTS PASSED
```

The application was compiled, packaged with `rpmbuild` and installed on a Jolla
Phone 2026 running Sailfish OS 5.2.0.22 (aarch64). Under Sailjail it starts from
the launcher, requests its three permissions once, scans a barcode with the
camera, and keeps its database in `~/.local/share/org.catima.sailfish/catima`.
The data of a pre-sandbox installation is migrated on first start.

The sandbox is not active when the binary is started from a terminal or over
SSH; use the Sailjail wrapper to reproduce what the launcher does:

```sh
sailjail /usr/bin/harbour-catima
```

With `[X-Sailjail] Permissions=Camera;Internet;UserDirs` in the desktop file,
the camera, the logo download and the Documents/Downloads pickers are the only
resources available beyond the application's own data directory.

`tests/manual/sandbox.qml` checks that from the inside: it prints the data
directory, the card count, the camera state, an export to `~/Downloads` and the
import of the file it just wrote.

```sh
CATIMA_QML_PATH=$PWD/tests/manual/sandbox.qml sailjail /usr/bin/harbour-catima
```

### Building on the device (no SDK)

Stock Sailfish 5.2 ships QtQml and QtMultimedia development files but **not
the QtQuick C++ headers** (`qt5-qtdeclarative-devel` only contains QtQml).
The application is still started with the official `SailfishApp::createView()`
`QQuickView` path; the missing QtQuick 5.6.3 public headers are taken from the
upstream source tree and pointed at by `INCLUDEPATH`.

Barcodes are rendered to PNG files by `BarcodeRenderer` and displayed with a
QML `Image`; the only QML item implemented in C++ is `BarcodeFilter`
(QtMultimedia).

```sh
# once, as root on the device
pkcon install gcc gcc-c++ make qt5-qtcore-devel qt5-qtgui-devel \
    qt5-qtsql-devel qt5-qtnetwork-devel qt5-qtdeclarative-devel \
    qt5-qtmultimedia-devel libsailfishapp-devel zxing-cpp-devel zlib-devel

# QtQuick 5.6.3 public headers (not packaged on the device)
#   extract qtdeclarative-opensource-src-5.6.3/src/quick/{qtquickglobal.h,
#   items/qquickitem.h, items/qquickview.h, items/qquickwindow.h} into
#   ~/qtquick-headers/usr/include/QtQuick/
#   plus GLES2/EGL/KHR headers from mesa-llvmpipe-*-devel.rpm
#   and a QtQuick module header including the four files above.

# build as defaultuser
mkdir -p ~/catima-build && cd ~/catima-build
qmake ~/catima-src/harbour-catima.pro && make -j4
```

`qt5-qtgui-devel` normally depends on `libEGL-devel`/`libGLESv2-devel`.
On a device where PackageKit refuses that dependency, install it with
`rpm -Uvh --nodeps` and create the linker names if they are missing:

```sh
ln -s /usr/lib64/libGLESv2.so.2 /usr/lib64/libGLESv2.so
ln -s /usr/lib64/libEGL.so.1 /usr/lib64/libEGL.so
```

These symlinks are only needed to link; the application's runtime
dependencies are the versioned libraries already installed by Sailfish.

### Camera permissions

Sailfish grants camera access to ordinary applications; no runtime permission
prompt is involved. If the viewfinder stays black, check that the application
is allowed to use the camera and that no other process (the Camera app) holds
it. The torch button maps to `Camera.FlashOn`, which some devices implement as
a continuous light and others ignore while the viewfinder is running.

### Screen brightness

Sailfish does not expose a supported API to change the system brightness from
an application. The barcode page therefore shows a white full-screen
background and keeps the display awake with `Nemo.KeepAlive`
(`libkeepalive`). This is what makes the code scannable in
practice; do not expect the `mcetool -b100` behaviour without root.

## 5. Reproducible source tarball

```sh
git archive --format=tar.bz2 --prefix=harbour-catima-0.1.0/ \
    -o harbour-catima-0.1.0.tar.bz2 HEAD
```

No submodule is required: zxing-cpp is taken from the system.
