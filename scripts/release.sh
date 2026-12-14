#!/usr/bin/env bash
# Prepare the checksums of a release, and refuse to do it for the wrong commit.
#
#   scripts/release.sh                 # tag v<version from CMakeLists.txt>
#   scripts/release.sh v0.13.0-rc1     # another tag
#
# The script stops before it writes anything when:
#   * CMakeLists.txt has no readable version,
#   * the tag does not exist,
#   * the tag does not point at HEAD.
#
# Otherwise it regenerates releases/SHA256SUMS.txt from the PKGStudio-<version>-*
# files in releases/, then reads the file back and verifies every checksum it
# lists. A line whose file is not in releases/ is kept unchanged and reported,
# because some assets (the Linux tarball, for example) are built and uploaded by
# CI and never committed here.
#
# It does not commit, tag, push or upload. Commit releases/SHA256SUMS.txt
# yourself, then publish the tag.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

RELEASES="releases"
SUMS="$RELEASES/SHA256SUMS.txt"

VERSION="$(sed -n 's/^    VERSION \([0-9][0-9.]*\)$/\1/p' CMakeLists.txt | head -1)"
if [ -z "$VERSION" ]; then
    echo "error: could not read the project version from CMakeLists.txt" >&2
    exit 1
fi

TAG="${1:-v$VERSION}"
if [ "$TAG" != "v$VERSION" ]; then
    echo "warning: tag $TAG does not match the project version $VERSION" >&2
fi

# --- the tag must exist and must be the commit being released -----------------
if ! TAG_COMMIT="$(git rev-parse --verify --quiet "refs/tags/$TAG^{commit}")"; then
    echo "error: tag $TAG does not exist" >&2
    echo "       create it first: git tag -a $TAG -m \"PKG Studio $VERSION\"" >&2
    exit 1
fi
HEAD_COMMIT="$(git rev-parse HEAD)"
if [ "$TAG_COMMIT" != "$HEAD_COMMIT" ]; then
    echo "error: tag $TAG points at ${TAG_COMMIT:0:7}, not at HEAD ${HEAD_COMMIT:0:7}" >&2
    AHEAD="$(git rev-list --count "$TAG_COMMIT..$HEAD_COMMIT")"
    if [ "$AHEAD" != "0" ]; then
        echo "       HEAD has $AHEAD commit(s) after the tag:" >&2
        git --no-pager log --oneline "$TAG_COMMIT..$HEAD_COMMIT" | sed 's/^/         /' >&2
        echo "       move the tag, or check out the tagged commit and release that" >&2
    else
        echo "       HEAD is not part of that tag's history" >&2
    fi
    exit 1
fi

if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    echo "warning: the working tree has uncommitted changes; they are not part of $TAG" >&2
fi

# --- collect the assets of this version ---------------------------------------
contains() {
    local needle="$1"
    shift
    local item
    for item in "$@"; do
        [ "$item" = "$needle" ] && return 0
    done
    return 1
}

ASSETS=()
for file in "$RELEASES"/PKGStudio-"$VERSION"-*; do
    [ -f "$file" ] && ASSETS+=("$(basename "$file")")
done
if [ ${#ASSETS[@]} -eq 0 ]; then
    echo "error: no PKGStudio-$VERSION-* files in $RELEASES/" >&2
    exit 1
fi

hash_of() {
    sha256sum "$1" | cut -d' ' -f1
}

TMP="$(mktemp "$RELEASES/.SHA256SUMS.XXXXXX")"
trap 'rm -f "$TMP"' EXIT
: > "$TMP"

# --- keep the existing order, recompute the files that are here ---------------
LISTED=()
KEPT=()
if [ -f "$SUMS" ]; then
    while read -r hash name; do
        [ -n "$hash" ] || continue
        name="${name#\*}"
        [ -n "$name" ] || continue
        LISTED+=("$name")
        if [ -f "$RELEASES/$name" ]; then
            printf '%s  %s\n' "$(hash_of "$RELEASES/$name")" "$name" >> "$TMP"
        else
            printf '%s  %s\n' "$hash" "$name" >> "$TMP"
            KEPT+=("$name")
        fi
    done < "$SUMS"
fi

# --- add assets that have no line yet, in a stable order ----------------------
ADDED=()
for name in "${ASSETS[@]}"; do
    if ! contains "$name" ${LISTED[@]+"${LISTED[@]}"}; then
        ADDED+=("$name")
    fi
done
if [ ${#ADDED[@]} -gt 0 ]; then
    while IFS= read -r name; do
        printf '%s  %s\n' "$(hash_of "$RELEASES/$name")" "$name" >> "$TMP"
    done < <(printf '%s\n' "${ADDED[@]}" | LC_ALL=C sort)
fi

if [ -f "$SUMS" ] && cmp -s "$TMP" "$SUMS"; then
    echo "$SUMS is already correct"
else
    mv "$TMP" "$SUMS"
    trap - EXIT
    echo "wrote $SUMS"
fi

# --- verify the file that is now on disk -------------------------------------
STATUS=0
COUNT=0
MISSING=()
CHECKED=()
while read -r hash name; do
    [ -n "$hash" ] || continue
    name="${name#\*}"
    [ -n "$name" ] || continue
    CHECKED+=("$name")
    if [ ! -f "$RELEASES/$name" ]; then
        MISSING+=("$name")
        continue
    fi
    actual="$(hash_of "$RELEASES/$name")"
    COUNT=$((COUNT + 1))
    if [ "$actual" != "$hash" ]; then
        echo "error: $name does not match its checksum" >&2
        echo "       listed $hash" >&2
        echo "       actual $actual" >&2
        STATUS=1
    fi
done < "$SUMS"

for name in "${ASSETS[@]}"; do
    if ! contains "$name" ${CHECKED[@]+"${CHECKED[@]}"}; then
        echo "error: $name is in $RELEASES/ but not in $SUMS" >&2
        STATUS=1
    fi
done

if [ "$STATUS" -ne 0 ]; then
    exit 1
fi

echo "verified $COUNT checksum(s) for $TAG ($VERSION)"
if [ ${#MISSING[@]} -gt 0 ]; then
    for name in "${MISSING[@]}"; do
        echo "  kept as committed, not in $RELEASES/: $name"
    done
fi
echo "next: commit $SUMS and publish $TAG"
