#!/usr/bin/env bash
# Create the directory layout that scripts/toolchain-env.sh expects, on a
# normal Debian/Ubuntu host (the GitHub Ubuntu runner).
#
#   scripts/setup-toolchain.sh   # self-contained container: downloads Qt and
#                                # extracts the runtime libraries
#   scripts/ci-prepare-linux.sh  # CI host: uses the distribution libraries
#
# Qt must already be installed at .tooling/Qt/<version>/gcc_64; the Linux
# workflow does this with install-qt-action. Set PKGSTUDIO_QT_VERSION to choose
# the version; the same variable drives toolchain-env.sh, so the layout, the
# build and the bundle always use one Qt. Without it the highest installed
# version is used.
#
# The script only fills in the parts the build and packaging scripts read:
#
#   .tooling/fonts.conf                         headless rendering fonts
#   .tooling/sysroot/usr/share/fonts/truetype   fonts copied into the tarball
#   .tooling/sysroot/usr/lib/x86_64-linux-gnu   rpath-link target
#   .tooling/linklib                            extra link directory
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

QT_VERSION="${PKGSTUDIO_QT_VERSION:-}"
if [ -n "$QT_VERSION" ]; then
    QT_ROOT="$ROOT/.tooling/Qt/$QT_VERSION/gcc_64"
    if [ ! -d "$QT_ROOT" ]; then
        echo "error: Qt $QT_VERSION is not installed at $QT_ROOT" >&2
        echo "       install-qt-action with dir: <workspace>/.tooling writes that path" >&2
        exit 1
    fi
else
    QT_ROOT="$(ls -d "$ROOT"/.tooling/Qt/*/gcc_64 2>/dev/null | LC_ALL=C sort -V | tail -1 || true)"
    if [ -z "$QT_ROOT" ] || [ ! -d "$QT_ROOT" ]; then
        echo "error: no Qt found under $ROOT/.tooling/Qt" >&2
        echo "       set PKGSTUDIO_QT_VERSION, or install Qt there first" >&2
        exit 1
    fi
fi
QT_VERSION="$(basename "$(dirname "$QT_ROOT")")"

if [ ! -d /usr/lib/x86_64-linux-gnu ]; then
    echo "error: /usr/lib/x86_64-linux-gnu is missing; this script expects Debian/Ubuntu" >&2
    exit 1
fi

mkdir -p .tooling/sysroot/usr/share/fonts/truetype .tooling/sysroot/usr/lib .tooling/linklib
ln -sfn /usr/lib/x86_64-linux-gnu .tooling/sysroot/usr/lib/x86_64-linux-gnu

FONTS="$ROOT/.tooling/sysroot/usr/share/fonts/truetype/dejavu"
if [ -d /usr/share/fonts/truetype/dejavu ]; then
    cp -a /usr/share/fonts/truetype/dejavu "$ROOT/.tooling/sysroot/usr/share/fonts/truetype/"
elif [ ! -d "$FONTS" ]; then
    echo "warning: no DejaVu fonts found; the tarball will use system fonts" >&2
fi

cat > .tooling/fonts.conf <<EOF
<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "fonts.dtd">
<fontconfig>
  <dir>$ROOT/.tooling/sysroot/usr/share/fonts</dir>
  <cachedir>$ROOT/.tooling/fontcache</cachedir>
</fontconfig>
EOF

echo "Toolchain layout ready for Qt $QT_VERSION at $QT_ROOT"
