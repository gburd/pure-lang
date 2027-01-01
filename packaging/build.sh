#!/usr/bin/env bash
# build.sh NAME TARBALL OUTDIR: build and test the package for a distribution,
# as root in a container of it. NAME is fedora, debian, alpine or arch.
set -euo pipefail
name=$1 tarball=$(realpath "$2")
mkdir -p "$3"
out=$(realpath "$3")
here=$(cd "$(dirname "$0")" && pwd)
version=$(basename "$tarball" .tar.gz)
version=${version#pure-}

# The package tools refuse to run as root, or warn about it.
build=/var/tmp/pure-build
mkdir -p "$build"
cp "$tarball" "$build"

case $name in
fedora)
  dnf -y install rpm-build 'dnf-command(builddep)'
  mkdir -p "$build"/SOURCES
  cp "$tarball" "$build"/SOURCES
  dnf -y builddep "$here"/pure.spec
  useradd -m builder
  chown -R builder "$build"
  runuser -u builder -- rpmbuild -ba --define "_topdir $build" "$here"/pure.spec
  find "$build"/RPMS "$build"/SRPMS -name '*.rpm' ! -name '*-debug*' -exec cp {} "$out" \;
  dnf -y install "$build"/RPMS/*/pure-{,libs-,devel-}"$version"-*.rpm
  ;;
debian)
  export DEBIAN_FRONTEND=noninteractive
  echo "deb http://deb.debian.org/debian stable-backports main" >/etc/apt/sources.list.d/backports.list
  apt-get update
  apt-get -y install build-essential devscripts equivs
  cp "$tarball" "$build/pure_$version.orig.tar.gz"
  tar -C "$build" -xzf "$tarball"
  cd "$build/pure-$version"
  mk-build-deps -i -r -t 'apt-get -y --no-install-recommends' debian/control
  useradd -m builder
  chown -R builder "$build"
  runuser -u builder -- dpkg-buildpackage -us -uc -b
  cp "$build"/*.deb "$out"
  apt-get -y install "$build"/{pure,libpure8,pure-dev}_"$version"-*.deb
  ;;
alpine)
  apk add alpine-sdk
  cp "$here"/APKBUILD "$build"
  adduser -D builder
  addgroup builder abuild
  chown -R builder "$build"
  cd "$build"
  su builder -c "abuild-keygen -an && abuild checksum"
  find /home/builder -name '*.rsa.pub' -exec cp {} /etc/apk/keys \;
  su builder -c "REPODEST=$build/packages abuild -r"
  find "$build"/packages -name '*.apk' -exec cp {} "$out" \;
  apk add --allow-untrusted "$out"/pure-lang-"$version"-*.apk
  ;;
arch)
  pacman -Syu --noconfirm --needed base-devel
  cp "$here"/PKGBUILD "$build"
  useradd -m builder
  echo 'builder ALL=(ALL) NOPASSWD: /usr/bin/pacman' >/etc/sudoers.d/builder
  chown -R builder "$build"
  cd "$build"
  runuser -u builder -- makepkg -s --noconfirm
  find "$build" -maxdepth 1 -name '*.pkg.tar.zst' ! -name '*-debug-*' -exec cp {} "$out" \;
  pacman -U --noconfirm "$out"/*.pkg.tar.zst
  ;;
*)
  echo "unknown distribution '$name'" >&2
  exit 1
  ;;
esac

# The installed program must run with the installed library.
[ "$(echo 'foldl (+) 0 (1..10);' | pure -q)" = 55 ]
pure --version
ls -l "$out"
