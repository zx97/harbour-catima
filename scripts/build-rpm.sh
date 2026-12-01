#!/bin/sh
# Build the Sailfish OS RPM with rpmbuild, without the Sailfish SDK.
#
# The source archive is laid out like a GitHub tag archive -- a single
# harbour-catima-<version>/ directory -- so the very same file can be uploaded
# to OBS or attached to a release.
#
#   ./scripts/build-rpm.sh
#
# Requires rpm-build (pkcon install rpm-build) and the build dependencies from
# the spec, which on a Sailfish device means the -devel packages listed in
# BUILDING.md.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
spec="$root/rpm/harbour-catima.spec"

read_spec() {
    sed -n "s/^$1:[[:space:]]*\([^[:space:]]*\).*/\1/p" "$spec" | head -1
}

name=$(read_spec Name)
version=$(read_spec Version)
if [ -z "$name" ] || [ -z "$version" ]; then
    echo "cannot read Name/Version from $spec" >&2
    exit 1
fi

topdir=${RPM_TOPDIR:-$HOME/rpmbuild}
mkdir -p "$topdir/SOURCES" "$topdir/RPMS" "$topdir/SRPMS" "$topdir/BUILD" "$topdir/BUILDROOT"

staging=$(mktemp -d -p /dev/shm catima-rpm.XXXXXX)
trap 'rm -rf "$staging"' EXIT

# Commit first: the archive is built from HEAD so no build artefact and no
# stray file ends up in the package.
git -C "$root" archive --format=tar --prefix="$name-$version/" HEAD \
    | tar -x -C "$staging"
tar czf "$topdir/SOURCES/$name-$version.tar.gz" -C "$staging" "$name-$version"

echo "==> $topdir/SOURCES/$name-$version.tar.gz"
rpmbuild -ba --define "_topdir $topdir" "$spec"

echo
echo "RPM:"
find "$topdir/RPMS" -name "$name-$version-*.rpm"
