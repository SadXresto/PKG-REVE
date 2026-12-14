#!/usr/bin/env bash
# Prepare the checksums of a release, and refuse to do it for the wrong commit.
#
#   scripts/release.sh                 # tag v<version from CMakeLists.txt>
#   scripts/release.sh v0.13.0-rc1     # another tag
#   scripts/release.sh --check         # verify only, write nothing
#
# The script stops before it writes anything when:
#   * CMakeLists.txt has no readable version,
#   * the tag does not exist,
#   * the tag does not point at HEAD.
#
# Then it checks the committed releases/SHA256SUMS.txt against the files:
# a wrong hash, or a stored PKGStudio-<version>-* file without a line, is an
# error. A line whose file is not in releases/ is reported and kept, because
# some assets (the Linux tarball, for example) are built and uploaded by CI and
# never committed here.
#
# --check reports those errors and exits 1 without touching the file. Without
# it, the script regenerates the file, checks it again, and exits 1 when the
# committed file was wrong, so a fixed file still gets committed on purpose.
#
# It does not commit, tag, push or upload. Commit releases/SHA256SUMS.txt
# yourself, then publish the tag.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

RELEASES="releases"
SUMS="$RELEASES/SHA256SUMS.txt"
CHECK_ONLY=0
TAG_ARG=""

for arg in "$@"; do
    case "$arg" in
        --check | --verify)
            CHECK_ONLY=1
            ;;
        -h | --help)
            awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "${BASH_SOURCE[0]}"
            exit 0
            ;;
        -*)
            echo "error: unknown option $arg (try --help)" >&2
            exit 2
            ;;
        *)
            if [ -n "$TAG_ARG" ]; then
                echo "error: more than one tag given: $TAG_ARG and $arg" >&2
                exit 2
            fi
            TAG_ARG="$arg"
            ;;
    esac
done

VERSION="$(sed -n 's/^    VERSION \([0-9][0-9.]*\)$/\1/p' CMakeLists.txt | head -1)"
if [ -z "$VERSION" ]; then
    echo "error: could not read the project version from CMakeLists.txt" >&2
    exit 1
fi

TAG="${TAG_ARG:-v$VERSION}"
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

# --- helpers ------------------------------------------------------------------
contains() {
    local needle="$1"
    shift
    local item
    for item in "$@"; do
        [ "$item" = "$needle" ] && return 0
    done
    return 1
}

hash_of() {
    sha256sum "$1" | cut -d' ' -f1
}

# Checks a checksum file against the files in releases/. Sets MISSING_ASSETS
# and VERIFIED_COUNT, and returns 1 after printing every mismatch.
verify_sums() {
    local file="$1"
    local hash name actual problems=0 checked=()
    MISSING_ASSETS=()
    VERIFIED_COUNT=0

    if [ ! -f "$file" ]; then
        echo "error: $file does not exist" >&2
        return 1
    fi

    while read -r hash name; do
        [ -n "$hash" ] || continue
        name="${name#\*}"
        [ -n "$name" ] || continue
        checked+=("$name")
        if [ ! -f "$RELEASES/$name" ]; then
            MISSING_ASSETS+=("$name")
            continue
        fi
        actual="$(hash_of "$RELEASES/$name")"
        if [ "$actual" != "$hash" ]; then
            echo "error: $name has the wrong checksum in $file" >&2
            echo "       listed $hash" >&2
            echo "       actual $actual" >&2
            problems=$((problems + 1))
        fi
        VERIFIED_COUNT=$((VERIFIED_COUNT + 1))
    done < "$file"

    for name in "${ASSETS[@]}"; do
        if ! contains "$name" ${checked[@]+"${checked[@]}"}; then
            echo "error: $name is in $RELEASES/ but has no line in $file" >&2
            problems=$((problems + 1))
        fi
    done

    if [ "$problems" -gt 0 ]; then
        return 1
    fi
    return 0
}

report_missing() {
    local name
    for name in ${MISSING_ASSETS[@]+"${MISSING_ASSETS[@]}"}; do
        echo "  kept as committed, not in $RELEASES/: $name"
    done
}

# --- collect the assets of this version ---------------------------------------
ASSETS=()
for file in "$RELEASES"/PKGStudio-"$VERSION"-*; do
    [ -f "$file" ] && ASSETS+=("$(basename "$file")")
done
if [ ${#ASSETS[@]} -eq 0 ]; then
    echo "error: no PKGStudio-$VERSION-* files in $RELEASES/" >&2
    exit 1
fi

# --- check only ---------------------------------------------------------------
if [ "$CHECK_ONLY" -eq 1 ]; then
    if ! verify_sums "$SUMS"; then
        echo "  regenerate it with: scripts/release.sh $TAG" >&2
        exit 1
    fi
    echo "$SUMS is correct for $TAG ($VERSION)"
    echo "verified $VERIFIED_COUNT checksum(s)"
    report_missing
    exit 0
fi

# --- check the committed file before it is rewritten --------------------------
STALE=0
if [ -f "$SUMS" ]; then
    if ! verify_sums "$SUMS"; then
        STALE=1
    fi
fi

# --- keep the existing order, recompute the files that are here ---------------
TMP="$(mktemp "$RELEASES/.SHA256SUMS.XXXXXX")"
trap 'rm -f "$TMP"' EXIT
: > "$TMP"

LISTED=()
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

# --- check the file that is now on disk --------------------------------------
if ! verify_sums "$SUMS"; then
    echo "error: $SUMS is still inconsistent after the rewrite" >&2
    exit 1
fi

if [ "$STALE" -eq 1 ]; then
    echo "error: the committed $SUMS did not match $RELEASES/" >&2
    echo "       the corrected file is written; review, commit and push it" >&2
    exit 1
fi

echo "verified $VERIFIED_COUNT checksum(s) for $TAG ($VERSION)"
report_missing
echo "next: commit $SUMS and publish $TAG"
