#!/bin/bash

#
# Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
# SPDX-License-Identifier: BSD-2-Clause-Patent
#
# BuildOpenBoardPkg.sh - Generic EDK2 Open Board Package build script
#
# Usage: BuildOpenBoardPkg.sh --silicon <name> [OPTIONS]
#

# Source path configuration (toolchain paths, repo URLs, etc.)
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=SetupPathTemplate.sh
. "${SCRIPT_DIR}/SetupPathTemplate.sh" || { echo "[ERROR] Failed to source SetupPathTemplate.sh" >&2; exit 1; }

# Helper function for error messages
exit_error() {
    echo "[ERROR] $*" >&2
    exit 1
}

# $1: optional reason shown when no toolchain is found.
detect_gcc_aarch64_prefix() {
    # A prefix set in the environment wins. It may be empty for a native build.
    if [ -n "${GCC_AARCH64_PREFIX+set}" ]; then
        export GCC_AARCH64_PREFIX
        return 0
    fi

    if [ -n "${AARCH64_TOOLCHAIN_PREFIX:-}" ]; then
        command -v "${AARCH64_TOOLCHAIN_PREFIX}gcc" &> /dev/null \
            || exit_error "AARCH64_TOOLCHAIN_PREFIX is set, but ${AARCH64_TOOLCHAIN_PREFIX}gcc was not found."
        echo "Using AARCH64_TOOLCHAIN_PREFIX: ${AARCH64_TOOLCHAIN_PREFIX}"
        export GCC_AARCH64_PREFIX="${AARCH64_TOOLCHAIN_PREFIX}"
        return 0
    fi

    echo "Auto-detecting GCC toolchain..."
    if [ "$(uname -m)" = "aarch64" ] && command -v gcc &> /dev/null; then
        echo "AArch64 host, using the native toolchain"
        export GCC_AARCH64_PREFIX=
    elif command -v aarch64-linux-gnu-gcc &> /dev/null; then
        echo "Found aarch64-linux-gnu-gcc, using GNU toolchain"
        export GCC_AARCH64_PREFIX=aarch64-linux-gnu-
    else
        exit_error "${1:-No suitable GCC toolchain found.} Install gcc (AArch64 host) or aarch64-linux-gnu-gcc, or set AARCH64_TOOLCHAIN_PREFIX in SetupPathTemplate.sh."
    fi
}

setup_qtestsign() {
    if [ -n "${QTESTSIGN:-}" ]; then
        [ -f "$QTESTSIGN" ] || exit_error "QTESTSIGN does not exist: $QTESTSIGN"
        export QTESTSIGN
    elif [ -f "${WORKSPACE}/qtestsign/qtestsign.py" ]; then
        export QTESTSIGN="${WORKSPACE}/qtestsign/qtestsign.py"
    elif [ -d "${WORKSPACE}/qtestsign" ]; then
        exit_error "${WORKSPACE}/qtestsign exists but qtestsign.py is missing; remove it or set QTESTSIGN"
    else
        echo "Cloning qtestsign..."
        git clone "${QTESTSIGN_REPO}" "${WORKSPACE}/qtestsign" \
            || exit_error "Failed to clone qtestsign"
        export QTESTSIGN="${WORKSPACE}/qtestsign/qtestsign.py"
    fi
}

usage() {
    echo ""
    echo "Usage: $0 --silicon <name> [OPTIONS]"
    echo ""
    echo "Required:"
    echo "  --silicon <name>        Silicon/platform name (e.g., glymur). Case-insensitive."
    echo ""
    echo "Options:"
    echo "  -b <build_type>         Build type: DEBUG, RELEASE, NOOPT, or comma-separated"
    echo "                          combination (e.g., DEBUG,RELEASE). Default: DEBUG"
    echo "  -t <toolchain>          Toolchain: GCC, CLANGDWARF (default: GCC)"
    echo "  -n <cores>              Number of parallel build threads (default: 1)"
    echo "  --signing-tool <tool>   Signing tool: sectools, qtestsign (default: sectools)"
    echo "  --pkg-name <name>       Override the derived package name (e.g. GlymurOpenBoardPkg)."
    echo "                          Lets multiple board packages share one --silicon entry."
    echo "  -h                      Show this help message"
    echo ""
    echo "Examples:"
    echo "  $0 --silicon glymur"
    echo "  $0 --silicon Glymur -b RELEASE -t CLANGDWARF -n 8"
    echo "  $0 --silicon glymur -b DEBUG,RELEASE -n 4"
    echo "  $0 --silicon glymur --signing-tool qtestsign -n 4"
    echo "  $0 --silicon glymur --pkg-name GlymurOpenBoardPkg --signing-tool qtestsign"
    echo ""
}

# Defaults
BUILD_TYPE="DEBUG"
TOOLCHAIN="GCC"
CORES=$((`getconf _NPROCESSORS_ONLN`))
SIGNING_TOOL="sectools"
SILICON=""
PKG_NAME=""

# Parse options using getopt (supports both short and long options)
PARSED=$(getopt -o hb:t:n: --long silicon:,signing-tool:,pkg-name: -n "$0" -- "$@") \
    || { usage; exit 1; }
eval set -- "$PARSED"

while true; do
    case "$1" in
        -h)             usage; exit 0 ;;
        --silicon)      SILICON="$2";       shift 2 ;;
        -b)             BUILD_TYPE="$2";    shift 2 ;;
        -t)             TOOLCHAIN="$2";     shift 2 ;;
        -n)             CORES="$2";         shift 2 ;;
        --signing-tool) SIGNING_TOOL="$2";  shift 2 ;;
        --pkg-name)     PKG_NAME="$2";      shift 2 ;;
        --)             shift; break ;;
        *)              exit_error "Unknown option: $1" ;;
    esac
done

# Validate required options
[ -z "$SILICON" ] && exit_error "--silicon is required. Use -h for help."

# Normalize silicon name to lowercase
SILICON=$(echo "$SILICON" | tr '[:upper:]' '[:lower:]')

# Parse and validate each build type in the (possibly comma-separated) list
BUILD_TYPES=()
IFS=',' read -ra _BT_LIST <<< "$BUILD_TYPE"
for _bt in "${_BT_LIST[@]}"; do
    case "$_bt" in
        DEBUG|RELEASE|NOOPT)
            BUILD_TYPES+=("$_bt")
            ;;
        *)
            exit_error "Invalid build type '$_bt'. Must be DEBUG, RELEASE, or NOOPT."
            ;;
    esac
done

# Validate toolchain
case "$TOOLCHAIN" in
    GCC|CLANGDWARF) ;;
    *) exit_error "Invalid toolchain '$TOOLCHAIN'. Must be GCC or CLANGDWARF." ;;
esac

# Validate signing tool
case "$SIGNING_TOOL" in
    sectools|qtestsign) ;;
    *) exit_error "Invalid signing tool '$SIGNING_TOOL'. Must be sectools or qtestsign." ;;
esac

# -----------------------------------------------------------------------
# Silicon-specific lookup table
# Add new silicon entries here as needed.
# -----------------------------------------------------------------------
case "$SILICON" in
    glymur)
        LOAD_ADDR="0xA7000000"
        QTESTSIGN_VER="v7"
        PKG_SUFFIX="MinPlatformPkg"
        FD_NAME="Glymur"
        ;;

    kodiak)
        LOAD_ADDR="0x9FC00000"
        QTESTSIGN_VER="v6"
        PKG_SUFFIX="MinPlatformPkg"
        FD_NAME="KodiakMinPlatformPkg"
        ;;
    nord)
        LOAD_ADDR="0xD8D00000"
        QTESTSIGN_VER="v7"
        PKG_SUFFIX="MinPlatformPkg"
        FD_NAME="NordMinPlatformPkg"
        ;;
    *)
        exit_error "Unknown silicon '$SILICON'. Add it to the lookup table in this script."
        ;;
esac

# -----------------------------------------------------------------------
# Derive all package names and paths from parameters
# -----------------------------------------------------------------------
SILICON_CAP="${SILICON^}"                                           # glymur  -> Glymur
PKG_NAME="${PKG_NAME:-${SILICON_CAP}${PKG_SUFFIX}}"                 # explicit --pkg-name wins; else derive
FD_UPPER=$(echo "$FD_NAME" | tr '[:lower:]' '[:upper:]')            # GLYMUR (fixed FD name for this silicon)

# -----------------------------------------------------------------------
# Some packages live in a shared family subdirectory rather than directly
# under Platform/Qualcomm. Add entries here as packages move/are added.
# -----------------------------------------------------------------------
case "$PKG_NAME" in
    GlymurMinPlatformPkg|GlymurOpenBoardPkg) PKG_SUBDIR="GlymurFamily" ;;
    NordMinPlatformPkg)                      PKG_SUBDIR="NordFamily" ;;
    KodiakMinPlatformPkg)                    PKG_SUBDIR="KodiakFamily" ;;
    *)                                       PKG_SUBDIR="" ;;
esac

DSC_PATH="edk2-platforms/Platform/Qualcomm/${PKG_SUBDIR:+${PKG_SUBDIR}/}${PKG_NAME}/${PKG_NAME}.dsc"

echo ""
echo "=========================================="
echo " BuildOpenBoardPkg.sh"
echo "=========================================="
echo " Silicon:      ${SILICON_CAP}"
echo " Package:      ${PKG_NAME}"
echo " Build type(s): $(IFS=','; echo "${BUILD_TYPES[*]}")"
echo " Toolchain:    ${TOOLCHAIN}"
echo " Cores:        ${CORES}"
echo " Signing tool: ${SIGNING_TOOL}"
echo "=========================================="
echo ""

# -----------------------------------------------------------------------
# Set up workspace (done once, outside the per-build-type loop)
# -----------------------------------------------------------------------
cd "${SCRIPT_DIR}/../../.." || exit_error "Failed to navigate to workspace root"
export WORKSPACE=$PWD

export PACKAGES_PATH=\
$WORKSPACE/edk2:\
$WORKSPACE/edk2-platforms:\
$WORKSPACE/edk2-platforms/Platform:\
$WORKSPACE/edk2/ArmPlatformPkg:\
$WORKSPACE/edk2-platforms/Platform/Qualcomm:\
$WORKSPACE/edk2-platforms/Platform/Qualcomm/GlymurFamily:\
$WORKSPACE/edk2-platforms/Platform/Qualcomm/NordFamily:\
$WORKSPACE/edk2-platforms/Platform/Qualcomm/KodiakFamily:\
$WORKSPACE/edk2-platforms/Platform/Qualcomm/Common:\
$WORKSPACE/edk2-platforms/Silicon/Qualcomm:\
$WORKSPACE/edk2-platforms/Silicon/Qualcomm/Common:\
$WORKSPACE/edk2-qualcomm-extra

# Initialize EDK2 build environment
cd "$WORKSPACE/edk2" || exit_error "Failed to enter edk2 directory"
. edksetup.sh || exit_error "edksetup.sh failed"
make -C BaseTools/ -j "${CORES}" || exit_error "BaseTools build failed"
cd "$WORKSPACE" || exit_error "Failed to return to workspace root"

# Verify all package paths exist
echo "Verifying package paths..."
for p in $(echo "$PACKAGES_PATH" | tr ':' ' '); do
    [ -d "$p" ] || echo "WARNING: Missing PATH: $p"
done

mkdir -p Build

if [ "$TOOLCHAIN" = "GCC" ] || [ "$SIGNING_TOOL" = "qtestsign" ]; then
    detect_gcc_aarch64_prefix
fi

if [ "$SIGNING_TOOL" = "qtestsign" ]; then
    setup_qtestsign
fi

# -----------------------------------------------------------------------
# Build loop (one iteration per build type)
# -----------------------------------------------------------------------
for BUILD_TYPE in "${BUILD_TYPES[@]}"; do

echo ""
echo "Building ${PKG_NAME} [${BUILD_TYPE}/${TOOLCHAIN}] with ${CORES} thread(s)..."

if [ "$TOOLCHAIN" = "GCC" ]; then
    build -b "$BUILD_TYPE" -a AARCH64 \
        -t GCC \
        -p "$DSC_PATH" \
        -n "$CORES" \
        -j "$WORKSPACE/Build/${PKG_NAME}.log" \
        -s \
        ${EXTRA_BUILD_FLAGS} \
        || exit_error "EDK2 build failed"

elif [ "$TOOLCHAIN" = "CLANGDWARF" ]; then
    export CLANGDWARF_BIN="${CLANG_BASE}/bin/"
    export CLANGDWARF_ARM_PREFIX="${CLANG_BASE}/tools/bin/"

    build -b "$BUILD_TYPE" -a AARCH64 \
        -t CLANGDWARF \
        -p "$DSC_PATH" \
        -n "$CORES" \
        -j "$WORKSPACE/Build/${PKG_NAME}.log" \
        -s \
        ${EXTRA_BUILD_FLAGS} \
        || exit_error "EDK2 build failed"
fi

# -----------------------------------------------------------------------
# Derive output paths
# -----------------------------------------------------------------------
OUTPUT_DIR="${BUILD_TYPE}_${TOOLCHAIN}"
FV_DIR="$WORKSPACE/Build/${PKG_NAME}/${OUTPUT_DIR}/FV"
FD_PATH="${FV_DIR}/${FD_UPPER}.fd"
UNSIGNED_DIR="${FV_DIR}/unsigned"
SIGNED_DIR="${FV_DIR}/signed"
UNSIGNED_ELF="${UNSIGNED_DIR}/uefi_unsigned.elf"
SIGNED_ELF="${SIGNED_DIR}/uefi.elf"
FINAL_ELF="${FV_DIR}/uefi.elf"

mkdir -p "$UNSIGNED_DIR"
mkdir -p "$SIGNED_DIR"

# -----------------------------------------------------------------------
# Sign the image
# -----------------------------------------------------------------------
echo ""
echo "Signing image with ${SIGNING_TOOL}..."

if [ "$SIGNING_TOOL" = "qtestsign" ]; then

    # qtestsign and the AArch64 tool prefix are resolved before the EDK2
    # build, so tools run during the build can use them as well.

    # Convert FD binary to AArch64 ELF object
    ${GCC_AARCH64_PREFIX}objcopy \
        -I binary -B aarch64 -O elf64-littleaarch64 \
        "$FD_PATH" "${FV_DIR}/edk2-elf.o" \
        || exit_error "objcopy failed"

    # Link into a proper ELF at the platform load address
    ${GCC_AARCH64_PREFIX}ld \
        "${FV_DIR}/edk2-elf.o" \
        -o "$UNSIGNED_ELF" \
        -EL \
        -T "${WORKSPACE}/edk2-platforms/Silicon/Qualcomm/ElfPayload.lds" \
        --defsym=ELFENTRY=${LOAD_ADDR} \
        -Ttext=${LOAD_ADDR} \
        || exit_error "ld failed"
    rm -f "${FV_DIR}/edk2-elf.o"

    # Sign with qtestsign
    "$QTESTSIGN" \
        -${QTESTSIGN_VER} aboot \
        -o "$SIGNED_ELF" \
        "$UNSIGNED_ELF" \
        || exit_error "qtestsign failed"

fi

# Copy signed ELF to FV root for easy access
cp "$SIGNED_ELF" "$FINAL_ELF" || exit_error "Failed to copy final uefi.elf to FV root"

echo ""
echo "=========================================="
echo " Build complete! [${BUILD_TYPE}/${TOOLCHAIN}]"
echo "------------------------------------------"
echo " Unsigned: ${UNSIGNED_ELF}"
echo " Signed:   ${SIGNED_ELF}"
echo " Final:    ${FINAL_ELF}"
echo "=========================================="
echo ""

done
