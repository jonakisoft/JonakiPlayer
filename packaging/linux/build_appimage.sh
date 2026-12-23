#!/usr/bin/env bash
# ==============================================================================
# JonakiPlayer - Linux AppImage Packaging Recipe
# Packages JonakiPlayer into a standalone x86_64 AppImage using linuxdeploy
# and linuxdeploy-plugin-qt.
# ==============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"

BUILD_DIR="${REPO_ROOT}/build"
DIST_DIR="${REPO_ROOT}/dist"
APP_VERSION=""

# Parse CLI arguments
while [[ $# -gt 0 ]]; do
    case "$1" in
        --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --dist-dir)
            DIST_DIR="$2"
            shift 2
            ;;
        --version)
            APP_VERSION="$2"
            shift 2
            ;;
        *)
            echo "Unknown argument: $1" >&2
            echo "Usage: $0 [--build-dir <dir>] [--dist-dir <dir>] [--version <x.y.z>]" >&2
            exit 1
            ;;
    esac
done

# Detect version from CMakeLists.txt if not provided
if [[ -z "$APP_VERSION" ]]; then
    APP_VERSION=$(sed -n '/project(JonakiPlayer/,/)/{s/.*VERSION[[:space:]]\+\([0-9.]\+\).*/\1/p}' "${REPO_ROOT}/CMakeLists.txt" | head -n1 || true)
    if [[ -z "$APP_VERSION" ]]; then
        APP_VERSION="0.1.5"
    fi
fi

echo "================================================================================"
echo "JonakiPlayer Linux AppImage Packaging (v${APP_VERSION})"
echo "Build Directory: ${BUILD_DIR}"
echo "Dist Directory:  ${DIST_DIR}"
echo "================================================================================"

mkdir -p "${DIST_DIR}"

APPDIR=$(mktemp -d -t jonaki-appdir-XXXXXX)
chmod 755 "$APPDIR"
cleanup() {
    rm -rf "$APPDIR"
}
trap cleanup EXIT

echo "--- 1. Installing to AppDir prefix: ${APPDIR}/usr ---"
cmake --install "${BUILD_DIR}" --prefix "${APPDIR}/usr"

echo "--- 2. Enforcing Clean-Room Integrity (TDR-011) ---"
VIOLATIONS=$(find "${APPDIR}" -type f \( -iname "*.dsf" -o -iname "*.bmp" -o -iname "Main.png" \) -o -type d -iname "reference" || true)
if [[ -n "$VIOLATIONS" ]]; then
    echo "CRITICAL AUDIT FAILURE (TDR-011): Forbidden reference assets found in AppDir:" >&2
    echo "$VIOLATIONS" >&2
    exit 2
fi
echo "Audit PASS: Zero proprietary PotPlayer assets found."

echo "--- 3. Locating linuxdeploy and plugins ---"
LINUXDEPLOY_BIN="${LINUXDEPLOY:-$(which linuxdeploy 2>/dev/null || true)}"
LINUXDEPLOY_QT_BIN="${LINUXDEPLOY_PLUGIN_QT:-$(which linuxdeploy-plugin-qt 2>/dev/null || true)}"

if [[ -z "$LINUXDEPLOY_BIN" ]] || [[ ! -x "$LINUXDEPLOY_BIN" ]]; then
    echo "linuxdeploy not found on PATH. Downloading official AppImage..."
    LINUXDEPLOY_BIN="${DIST_DIR}/linuxdeploy-x86_64.AppImage"
    if [[ ! -f "$LINUXDEPLOY_BIN" ]]; then
        wget -q -O "$LINUXDEPLOY_BIN" "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
        chmod +x "$LINUXDEPLOY_BIN"
    fi
fi

if [[ -z "$LINUXDEPLOY_QT_BIN" ]] || [[ ! -x "$LINUXDEPLOY_QT_BIN" ]]; then
    echo "linuxdeploy-plugin-qt not found on PATH. Downloading official AppImage..."
    LINUXDEPLOY_QT_BIN="${DIST_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage"
    if [[ ! -f "$LINUXDEPLOY_QT_BIN" ]]; then
        wget -q -O "$LINUXDEPLOY_QT_BIN" "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
        chmod +x "$LINUXDEPLOY_QT_BIN"
    fi
fi

# Ensure Qt 6 qmake is discoverable for linuxdeploy-plugin-qt (prefer qmake6 over qtchooser's qmake)
if [[ -z "${QMAKE:-}" ]]; then
    if which qmake6 >/dev/null 2>&1; then
        export QMAKE="$(which qmake6)"
    elif [[ -x /usr/lib/qt6/bin/qmake ]]; then
        export QMAKE="/usr/lib/qt6/bin/qmake"
    fi
fi

DESKTOP_FILE="${APPDIR}/usr/share/applications/org.jonakiplayer.JonakiPlayer.desktop"
ICON_FILE="${APPDIR}/usr/share/icons/hicolor/256x256/apps/org.jonakiplayer.JonakiPlayer.png"

OUTPUT_APPIMAGE="${DIST_DIR}/JonakiPlayer-${APP_VERSION}-x86_64.AppImage"

echo "--- 4. Executing linuxdeploy ---"
export VERSION="${APP_VERSION}"
export OUTPUT="${OUTPUT_APPIMAGE}"

"$LINUXDEPLOY_BIN" \
    --appdir "$APPDIR" \
    --desktop-file "$DESKTOP_FILE" \
    --icon-file "$ICON_FILE" \
    --plugin qt \
    --output appimage

if [[ -f "$OUTPUT_APPIMAGE" ]]; then
    echo "AppImage successfully built: $OUTPUT_APPIMAGE ($(stat -c%s "$OUTPUT_APPIMAGE") bytes)"
    
    # Calculate SHA256 checksum
    DIGEST=$(sha256sum "$OUTPUT_APPIMAGE" | awk '{print $1}')
    echo "${DIGEST}  $(basename "$OUTPUT_APPIMAGE")" >> "${DIST_DIR}/SHA256SUMS.txt"
    echo "SHA256: ${DIGEST}"
else
    echo "ERROR: AppImage generation failed." >&2
    exit 1
fi

echo "================================================================================"
echo "Linux AppImage Packaging Complete!"
echo "================================================================================"
