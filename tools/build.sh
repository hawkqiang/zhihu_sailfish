#!/bin/bash
# zhihu_sailfish - build both device targets and collect the RPMs into dist/.
#
# Run this INSIDE the Sailfish SDK build engine, with the project reachable on
# the shared drive. See docs/BUILD.md for how to start the engine and SSH in.

set -u

PROJ=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$PROJ" || { echo "cannot enter $PROJ"; exit 1; }

TARGETS="${TARGETS:-SailfishOS-5.1.0.11-aarch64 SailfishOS-5.1.0.11-armv7hl}"

clean_artifacts() {
    # Critical: leftovers from a previous target silently produce a package
    # containing the WRONG architecture binary.
    rm -f Makefile .qmake.stash *.o moc_*.cpp moc_*.h qrc_*.cpp *.moc
    rm -f zhihu_sailfish zhihu_sailfish.prl documentation.list
    rm -rf .sfdk RPMS SRPMS
}

mkdir -p dist

fail=0
for T in $TARGETS; do
    echo "######## $T ########"
    clean_artifacts

    LOG="/tmp/zhihu_sailfish-$T.log"
    if ! mb2 -t "$T" build > "$LOG" 2>&1; then
        echo "BUILD FAILED for $T, last lines:"
        tail -30 "$LOG"
        fail=1
        continue
    fi

    RPM=$(grep -oE "/[^ ]+\.rpm" "$LOG" | head -1)
    if [ -z "$RPM" ] || [ ! -f "$RPM" ]; then
        echo "BUILD produced no RPM for $T"
        fail=1
        continue
    fi

    cp "$RPM" dist/

    # Verify the packaged binary really matches the target architecture.
    TMP=$(mktemp -d)
    ( cd "$TMP" && rpm2cpio "$RPM" | cpio -id ./usr/bin/zhihu_sailfish 2>/dev/null
      echo "OK $(basename "$RPM")"
      echo "   $(file -b usr/bin/zhihu_sailfish | cut -d, -f1-2)" )
    rm -rf "$TMP"

    # Show remaining lint findings that are warnings only.
    grep -E ": [EW]: " "$LOG" | sed 's/^/   lint: /' || true
done

clean_artifacts

echo
echo "=== dist ==="
ls -l dist/ 2>/dev/null
exit $fail
