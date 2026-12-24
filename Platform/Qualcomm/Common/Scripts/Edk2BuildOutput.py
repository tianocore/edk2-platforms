## @file
#  Reads values from the output of a BaseTools build. Import this module;
#  it is not a script.
#
#  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

from pathlib import Path
import re


def read_pcd_value(arch_dirs, pcd_name):
    """Return a FixedAtBuild PCD value; all AutoGen.h files must agree."""
    pattern = re.compile(
        r"#define\s+_PCD_VALUE_%s\s+(0x[0-9A-Fa-f]+|[0-9]+)" % pcd_name
    )
    values = set()
    for arch_dir in arch_dirs:
        for autogen in Path(arch_dir).rglob("AutoGen.h"):
            match = pattern.search(autogen.read_text(errors="replace"))
            if match:
                values.add(int(match.group(1), 0))
    if len(values) != 1:
        raise RuntimeError(
            "expected one %s value in AutoGen.h, found [%s]"
            % (pcd_name, ", ".join(hex(value) for value in sorted(values)))
        )
    return values.pop()
