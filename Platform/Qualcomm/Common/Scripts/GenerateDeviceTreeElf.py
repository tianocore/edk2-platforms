#!/usr/bin/env python3
## @file
#  POSTBUILD step for the base DTB. This script copies the base DTB from the
#  BaseTools build to uefi_dtb.dtbs and makes uefi_dtbs.elf from it. If the
#  QTESTSIGN environment variable has a value, the script also signs the ELF.
#  The DSC gives its OUTPUT_DIRECTORY, and BaseTools adds the build options:
#
#    POSTBUILD = python3 Platform/Qualcomm/Common/Scripts/GenerateDeviceTreeElf.py --output-directory $(OUTPUT_DIRECTORY)
#
#  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

import BuildElfPayload
import Edk2BuildOutput


def package_dtb(target_dir, archs):
    """Make the DTB ELF for one <TARGET>_<TOOLCHAIN> build directory."""
    arch_dirs = [target_dir / arch for arch in archs]

    # Find the base DTB. The base DTB is in a module OUTPUT directory. Its
    # /board-id node has chip-info and does not have is-overlay. The script
    # does not use other DTBs, for example overlays. There must be only one
    # base DTB. fdtget is part of dtc and uses the same DTC_PREFIX.
    fdtget = os.environ.get("DTC_PREFIX", "") + "fdtget"
    found = []
    for arch_dir in arch_dirs:
        for path in sorted(arch_dir.glob("**/OUTPUT/**/*.dtb")):
            result = subprocess.run(
                [fdtget, "-p", str(path), "/board-id"],
                stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL,
                universal_newlines=True,
            )
            properties = result.stdout.split()
            if (
                result.returncode == 0
                and "chip-info" in properties
                and "is-overlay" not in properties
            ):
                found.append(path)
    if len(found) != 1:
        raise RuntimeError(
            "expected one base DTB (/board-id chip-info, no is-overlay) in a "
            "module OUTPUT directory under %s, found [%s]"
            % (
                ", ".join(str(path) for path in arch_dirs),
                ", ".join(str(path) for path in found),
            )
        )
    native_dtb = found[0]

    # The DTB size must not be more than the DT memory window.
    load_address = Edk2BuildOutput.read_pcd_value(arch_dirs, "PcdBootDtBase")
    max_size = Edk2BuildOutput.read_pcd_value(arch_dirs, "PcdBootDtSize")
    size = native_dtb.stat().st_size
    if size > max_size:
        raise RuntimeError(
            "%s is %d bytes, larger than PcdBootDtSize 0x%X"
            % (native_dtb, size, max_size)
        )

    # Make and sign the ELF with the same code as the UEFI FD ELF. This
    # script is in <repository>/Platform/Qualcomm/Common/Scripts.
    output_dir = target_dir / "DeviceTree"
    payload = output_dir / "uefi_dtb.dtbs"
    unsigned_elf = output_dir / "unsigned" / "uefi_dtb_unsigned.elf"
    signed_elf = output_dir / "signed" / "uefi_dtbs.elf"
    output_dir.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(native_dtb, payload)
    linker_script = (
        Path(__file__).resolve().parents[4] / "Silicon/Qualcomm/ElfPayload.lds"
    )
    qtestsign = None
    if os.environ.get("QTESTSIGN"):
        qtestsign = BuildElfPayload.find_qtestsign(None)
    else:
        print("[GenerateDeviceTreeElf.py] QTESTSIGN not set, DTB ELF left unsigned")
        # Remove the old signed ELF. It contains an earlier DTB.
        if signed_elf.exists():
            signed_elf.unlink()
    unsigned_elf.parent.mkdir(parents=True, exist_ok=True)
    BuildElfPayload.convert_binary_to_elf(
        payload, unsigned_elf, load_address, linker_script, nmagic=True
    )
    if qtestsign is None:
        elf = unsigned_elf
    else:
        signed_elf.parent.mkdir(parents=True, exist_ok=True)
        BuildElfPayload.sign_elf(
            qtestsign,
            os.environ.get("QTESTSIGN_VERSION")
            or BuildElfPayload.DEFAULT_QTESTSIGN_VERSION,
            BuildElfPayload.DEFAULT_QTESTSIGN_PROFILE,
            unsigned_elf,
            signed_elf,
        )
        elf = signed_elf
    print("[GenerateDeviceTreeElf.py] Wrote %s (%d-byte DTB)" % (elf, size))


def main():
    # Read the build options. BaseTools gives the build target as the last
    # argument. Only the all and fds targets make the FV. If the build has
    # more than one target or tool chain, -b or -t occurs more than one time.
    if sys.argv[-1] not in ("all", "fds"):
        return
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument("--output-directory", required=True)
    parser.add_argument("-b", "--buildtarget", action="append", required=True)
    parser.add_argument("-a", "--arch", action="append", required=True)
    parser.add_argument("-t", "--tagname", action="append", required=True)
    parser.add_argument("-m", "--module")
    options, _ = parser.parse_known_args()
    if options.module:
        print("[GenerateDeviceTreeElf.py] Skipped for a single-module build")
        return

    # Make one DTB ELF for each target and tool chain. BaseTools puts each
    # build in <OUTPUT_DIRECTORY>/<TARGET>_<TOOLCHAIN>. This path is
    # relative to WORKSPACE. If OUTPUT_DIRECTORY is an absolute path,
    # BaseTools uses it without a change.
    if "WORKSPACE" not in os.environ:
        raise RuntimeError("WORKSPACE must be set to the EDK II workspace root.")
    output_directory = Path(os.environ["WORKSPACE"]) / options.output_directory
    for target in options.buildtarget:
        for toolchain in options.tagname:
            package_dtb(
                output_directory / ("%s_%s" % (target, toolchain)), options.arch
            )


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, RuntimeError) as error:
        sys.exit("[GenerateDeviceTreeElf.py] ERROR: %s" % error)
