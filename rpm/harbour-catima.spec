%global _missing_build_ids_terminate_build 0

Name:       harbour-catima
Version:    1.0.0
Release:    1
Summary:    Loyalty and membership cards for Sailfish OS
Group:      Applications/Utility
License:    GPL-3.0-or-later
URL:        https://github.com/zx97/harbour-catima
Source0:    %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

Requires:   sailfishsilica-qt5
Requires:   qt5-qtmultimedia
Requires:   libsailfishapp
Requires:   openssl
Requires:   qt5-qtdeclarative
Requires:   qt5-qtdeclarative-import-multimedia
Requires:   qt5-plugin-sqldriver-sqlite
Requires:   sailfish-components-pickers-qt5
Requires:   libkeepalive
Requires:   zxing-cpp
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Gui)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Sql)
BuildRequires: pkgconfig(Qt5Multimedia)
BuildRequires: pkgconfig(Qt5Network)
BuildRequires: pkgconfig(zxing)
BuildRequires: libsailfishapp-devel
BuildRequires: qt5-qtdeclarative-devel
BuildRequires: zlib-devel
BuildRequires: openssl-devel
BuildRequires: qt5-qttools-linguist

%description
A native Sailfish OS wallet for store loyalty and membership cards.
Cards are stored locally in an SQLite database using Catima's schema, and
can be imported from or exported to Catima on Android (ZIP archive with
catima.csv and pictures, bare CSV, Catima.db, or catima.app sharing links).

Barcodes are rendered with zxing-cpp in all formats Catima supports and
can be scanned with the camera or decoded from a photo.

%prep
%setup -q

%build
lrelease translations/*.ts
%qmake5
%make_build

%install
%qmake5_install

# The qmake INSTALLS rules handle the binary and the QML tree; the desktop
# file and icons are installed explicitly.
install -d %{buildroot}%{_datadir}/applications
install -m 644 harbour-catima.desktop %{buildroot}%{_datadir}/applications/harbour-catima.desktop
for s in 86 108 128 172 256; do
    install -D -m 644 icons/${s}x${s}/harbour-catima.png \
        %{buildroot}%{_datadir}/icons/hicolor/${s}x${s}/apps/harbour-catima.png
done

# rpmbuild's brp-strip needs GNU xargs, which the stock device does not have
# (BusyBox xargs rejects "-d"). scripts/build-rpm.sh therefore skips the
# post-install scripts; stripping here keeps the local package as small as the
# one OBS produces.
%{__strip} %{buildroot}%{_bindir}/%{name}

%files
%defattr(-,root,root,-)
%license LICENSE
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Tue Dec 01 2026 manu <zx97@users.noreply.github.com> - 1.0.0-1
- First public release: cards, barcodes, camera scan, groups, logos,
  Catima import/export (CSV, ZIP, AES-256 encrypted ZIP, Catima.db,
  sharing links), five interface languages.

* Sun Nov 29 2026 manu <zx97@users.noreply.github.com> - 0.1.0-1
- Initial package
