#!/usr/bin/env python3
## @file
#  Convert a binary payload into a loadable AArch64 ELF image and optionally
#  sign it with qtestsign.
#
#  Used for the UEFI FD (uefi.elf); other payloads can reuse it. Callers
#  retain responsibility for payload validation.
#
#  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


DEFAULT_QTESTSIGN_VERSION = "v7"
DEFAULT_QTESTSIGN_PROFILE = "aboot"


def parse_int(value):
    try:
        return int(value, 0)
    except ValueError:
        raise argparse.ArgumentTypeError("invalid integer value: %s" % value)


def find_binary_tool(name, tool_prefix):
    # An empty prefix is valid and selects the native tools.
    prefix = tool_prefix
    if prefix is None:
        prefix = os.environ.get("GCC_AARCH64_PREFIX")
    if prefix is None:
        if platform.machine().lower() in ("aarch64", "arm64"):
            prefix = ""
        else:
            prefix = "aarch64-linux-gnu-"
    tool = prefix + name
    path = shutil.which(tool)
    if not path:
        raise RuntimeError("required tool '%s' not found" % tool)
    return path


def _run_tool(command, error_message):
    result = subprocess.run(command)
    if result.returncode != 0:
        raise RuntimeError(error_message)


def convert_binary_to_elf(
    input_path,
    elf_path,
    load_address,
    linker_script,
    little_endian=False,
    nmagic=False,
    tool_prefix=None,
):
    """Convert a binary payload into a loadable AArch64 ELF image.

    The intermediate object is written beside the ELF and removed after a
    successful link; it is kept for inspection if ld fails.
    """
    elf_path = Path(elf_path)
    objcopy = find_binary_tool("objcopy", tool_prefix)
    ld = find_binary_tool("ld", tool_prefix)

    object_path = elf_path.with_suffix(".o")
    objcopy_command = [
        objcopy,
        "-I", "binary",
        "-B", "aarch64",
        "-O", "elf64-littleaarch64",
        str(input_path),
        str(object_path),
    ]
    print(
        "[BuildElfPayload.py] Converting binary to object: %s -> %s"
        % (input_path, object_path)
    )
    _run_tool(
        objcopy_command,
        "objcopy conversion failed for %s" % input_path,
    )

    ld_command = [ld]
    if little_endian:
        ld_command.append("-EL")
    if nmagic:
        ld_command.append("--nmagic")
    ld_command.extend(
        (
            "-T", str(linker_script),
            "--defsym=ELFENTRY=0x%X" % load_address,
            "-Ttext=0x%X" % load_address,
            "-o", str(elf_path),
            str(object_path),
        )
    )
    print(
        "[BuildElfPayload.py] Linking AArch64 ELF: %s -> %s"
        % (object_path, elf_path)
    )
    _run_tool(
        ld_command,
        "ld failed while packaging %s" % input_path,
    )
    object_path.unlink()


def find_qtestsign(qtestsign):
    qtestsign = qtestsign or os.environ.get("QTESTSIGN")
    if not qtestsign:
        raise RuntimeError(
            "signing requires --qtestsign or the QTESTSIGN environment variable"
        )
    qtestsign = Path(qtestsign).expanduser()
    if not qtestsign.is_file():
        raise RuntimeError("qtestsign tool not found: %s" % qtestsign)
    return qtestsign


def sign_elf(qtestsign, qtestsign_version, qtestsign_profile, elf_path, signed_path):
    """Sign an ELF image with qtestsign."""
    qtestsign = Path(qtestsign)
    command = [str(qtestsign)]
    if qtestsign.suffix == ".py":
        command = [sys.executable, str(qtestsign)]
    command.extend(
        (
            "-%s" % qtestsign_version,
            qtestsign_profile,
            "-o", str(signed_path),
            str(elf_path),
        )
    )
    print("[BuildElfPayload.py] Signing ELF: %s -> %s" % (elf_path, signed_path))
    _run_tool(command, "qtestsign failed for %s" % elf_path)


def build_parser():
    parser = argparse.ArgumentParser(
        allow_abbrev=False,
        description=(
            "Convert a binary payload into a loadable AArch64 ELF image and "
            "optionally sign it with qtestsign. Payload validation remains "
            "the caller's responsibility."
        ),
    )
    parser.add_argument("--input", required=True, help="Input binary payload.")
    parser.add_argument("--output", required=True, help="Output ELF path.")
    parser.add_argument(
        "--load-address",
        required=True,
        type=parse_int,
        help="ELF entry point and LOAD segment address.",
    )
    parser.add_argument(
        "--linker-script",
        required=True,
        help="Linker script used to create the ELF image.",
    )
    parser.add_argument(
        "--little-endian",
        action="store_true",
        help="Link with ld -EL.",
    )
    parser.add_argument(
        "--nmagic",
        action="store_true",
        help="Link with ld --nmagic (no page alignment of the LOAD segment).",
    )
    parser.add_argument(
        "--tool-prefix",
        help=(
            "Prefix for AArch64 objcopy/ld, e.g. "
            "/opt/toolchain/bin/aarch64-none-elf-. Defaults to "
            "GCC_AARCH64_PREFIX, then to no prefix on an AArch64 host "
            "and aarch64-linux-gnu- elsewhere."
        ),
    )
    parser.add_argument(
        "--signed-output",
        help="Signed ELF path. When given, --output is signed with qtestsign.",
    )
    parser.add_argument(
        "--qtestsign",
        help="qtestsign tool path. Defaults to the QTESTSIGN environment variable.",
    )
    parser.add_argument(
        "--qtestsign-version",
        help="qtestsign image format version (default: %s)."
        % DEFAULT_QTESTSIGN_VERSION,
    )
    parser.add_argument(
        "--qtestsign-profile",
        help="qtestsign image profile (default: %s)." % DEFAULT_QTESTSIGN_PROFILE,
    )
    return parser


def main():
    parser = build_parser()
    args = parser.parse_args()
    if not args.signed_output and (
        args.qtestsign is not None
        or args.qtestsign_version is not None
        or args.qtestsign_profile is not None
    ):
        parser.error(
            "--qtestsign, --qtestsign-version and --qtestsign-profile "
            "require --signed-output"
        )

    output = Path(args.output)
    if args.signed_output:
        qtestsign = find_qtestsign(args.qtestsign)

    output.parent.mkdir(parents=True, exist_ok=True)
    convert_binary_to_elf(
        args.input,
        output,
        args.load_address,
        args.linker_script,
        little_endian=args.little_endian,
        nmagic=args.nmagic,
        tool_prefix=args.tool_prefix,
    )

    if args.signed_output:
        signed_output = Path(args.signed_output)
        signed_output.parent.mkdir(parents=True, exist_ok=True)
        sign_elf(
            qtestsign,
            args.qtestsign_version or DEFAULT_QTESTSIGN_VERSION,
            args.qtestsign_profile or DEFAULT_QTESTSIGN_PROFILE,
            output,
            signed_output,
        )


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, RuntimeError) as error:
        sys.exit("[BuildElfPayload.py] ERROR: %s" % error)
