#!/usr/bin/env bash
# ==============================================================================
# JonakiPlayer - Linux Packaging & Installation Verification Suite
# Validates Linux install prefix, desktop integration, AppStream metadata,
# TDR-011 clean-room exclusions, and CPack DEB package metadata.
# ==============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"

PREFIX_DIR=""
DEB_FILE=""
EXPECTED_VERSION="0.1.4"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix)
            PREFIX_DIR="$2"
            shift 2
            ;;
        --deb)
            DEB_FILE="$2"
            shift 2
            ;;
        --version)
            EXPECTED_VERSION="$2"
            shift 2
            ;;
        *)
            echo "Unknown argument: $1" >&2
            echo "Usage: $0 [--prefix <install-prefix>] [--deb <path.deb>] [--version <0.1.4>]" >&2
            exit 1
            ;;
    esac
done

echo "================================================================================"
echo "JonakiPlayer Linux Package Verification"
echo "Expected Version: ${EXPECTED_VERSION}"
echo "================================================================================"

# 1. Verify Install Prefix if provided or found in default build
if [[ -n "$PREFIX_DIR" ]] && [[ -d "$PREFIX_DIR" ]]; then
    echo "--- 1. Verifying Install Prefix: ${PREFIX_DIR} ---"

    BIN_PATH="${PREFIX_DIR}/bin/JonakiPlayer"
    if [[ ! -f "$BIN_PATH" ]]; then
        # Try usr/bin
        BIN_PATH="${PREFIX_DIR}/usr/bin/JonakiPlayer"
    fi

    if [[ ! -x "$BIN_PATH" ]]; then
        echo "ERROR: Executable not found or not executable at ${BIN_PATH}" >&2
        exit 1
    fi
    echo "  PASS: Binary exists at ${BIN_PATH}"

    # Verify RPATH hygiene (zero build directory references)
    if which readelf >/dev/null 2>&1; then
        RPATH_OUTPUT=$(readelf -d "$BIN_PATH" | grep -E 'RPATH|RUNPATH' || true)
        if echo "$RPATH_OUTPUT" | grep -q "build"; then
            echo "ERROR: Build tree RPATH leaked into binary: ${RPATH_OUTPUT}" >&2
            exit 1
        fi
        echo "  PASS: RPATH hygiene verified (no build-tree leakage)."
    fi

    # Verify Desktop file and AppStream metadata
    DESKTOP_PATH=$(find "$PREFIX_DIR" -name "org.jonakiplayer.JonakiPlayer.desktop" | head -n1 || true)
    METAINFO_PATH=$(find "$PREFIX_DIR" -name "org.jonakiplayer.JonakiPlayer.metainfo.xml" | head -n1 || true)

    if [[ -z "$DESKTOP_PATH" ]] || [[ ! -f "$DESKTOP_PATH" ]]; then
        echo "ERROR: Desktop entry org.jonakiplayer.JonakiPlayer.desktop not found!" >&2
        exit 1
    fi
    echo "  PASS: Desktop entry found at ${DESKTOP_PATH}"

    if which desktop-file-validate >/dev/null 2>&1; then
        desktop-file-validate "$DESKTOP_PATH"
        echo "  PASS: desktop-file-validate passed."
    fi

    if [[ -z "$METAINFO_PATH" ]] || [[ ! -f "$METAINFO_PATH" ]]; then
        echo "ERROR: AppStream metainfo org.jonakiplayer.JonakiPlayer.metainfo.xml not found!" >&2
        exit 1
    fi
    echo "  PASS: AppStream metainfo found at ${METAINFO_PATH}"

    if which appstreamcli >/dev/null 2>&1; then
        appstreamcli validate --no-net "$METAINFO_PATH"
        echo "  PASS: appstreamcli validation passed."
    fi

    # Verify Hicolor icons (16, 32, 48, 64, 128, 256, 512)
    echo "Verifying hicolor icons..."
    for sz in 16 32 48 64 128 256 512; do
        ICON_CANDIDATE=$(find "$PREFIX_DIR" -path "*/icons/hicolor/${sz}x${sz}/apps/org.jonakiplayer.JonakiPlayer.png" | head -n1 || true)
        if [[ -z "$ICON_CANDIDATE" ]] || [[ ! -f "$ICON_CANDIDATE" ]]; then
            echo "ERROR: Missing ${sz}x${sz} hicolor icon in prefix!" >&2
            exit 1
        fi
    done
    echo "  PASS: All 7 standard hicolor PNG icon sizes verified."

    # Verify Themes and License
    THEMES_DIR=$(find "$PREFIX_DIR" -path "*/jonaki/themes" -type d | head -n1 || true)
    if [[ -z "$THEMES_DIR" ]] || [[ ! -d "$THEMES_DIR" ]]; then
        echo "ERROR: Bundled themes directory not found in prefix!" >&2
        exit 1
    fi
    echo "  PASS: Bundled themes directory verified: ${THEMES_DIR}"

    # Clean-room audit
    echo "Auditing prefix for proprietary PotPlayer assets (TDR-011)..."
    VIOLATIONS=$(find "$PREFIX_DIR" -type f \( -iname "*.dsf" -o -iname "*.bmp" -o -iname "Main.png" \) -o -type d -iname "reference" || true)
    if [[ -n "$VIOLATIONS" ]]; then
        echo "CRITICAL AUDIT FAILURE (TDR-011): Forbidden reference assets found in install prefix:" >&2
        echo "$VIOLATIONS" >&2
        exit 2
    fi
    echo "  PASS: TDR-011 clean-room audit passed (zero proprietary assets in prefix)."
fi

# 2. Verify CPack DEB package if provided
if [[ -n "$DEB_FILE" ]] && [[ -f "$DEB_FILE" ]]; then
    echo "--- 2. Verifying CPack DEB Package: ${DEB_FILE} ---"

    if which dpkg-deb >/dev/null 2>&1; then
        echo "Inspecting DEB control info..."
        CONTROL_INFO=$(dpkg-deb -I "$DEB_FILE")
        echo "$CONTROL_INFO"

        if ! echo "$CONTROL_INFO" | grep -q "Package: jonakiplayer"; then
            echo "ERROR: DEB package name is not 'jonakiplayer'!" >&2
            exit 1
        fi

        if ! echo "$CONTROL_INFO" | grep -q "Version: ${EXPECTED_VERSION}"; then
            echo "ERROR: DEB package version does not match ${EXPECTED_VERSION}!" >&2
            exit 1
        fi

        if ! echo "$CONTROL_INFO" | grep -q "Depends:"; then
            echo "ERROR: DEB package missing Depends field (shlibdeps failed?)" >&2
            exit 1
        fi
        echo "  PASS: DEB metadata and automatically computed Depends verified."

        echo "Auditing DEB contents for clean-room integrity (TDR-011)..."
        CONTENTS=$(dpkg-deb -c "$DEB_FILE")
        if echo "$CONTENTS" | grep -Ei '\.dsf|\.bmp|Main\.png|/reference/'; then
            echo "CRITICAL AUDIT FAILURE (TDR-011): Forbidden assets detected inside DEB!" >&2
            exit 2
        fi
        echo "  PASS: DEB archive content clean-room audit passed."
    else
        echo "Notice: dpkg-deb not available on this host; skipping DEB inspection."
    fi
fi

echo "================================================================================"
echo "ALL LINUX PACKAGE VERIFICATIONS PASSED!"
echo "================================================================================"
