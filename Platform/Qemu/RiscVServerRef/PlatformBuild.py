# @file
# Script to build and boot the RiscVServerRef UEFI firmware with stuart
#
# Copyright (c) 2027, SiFive, Inc. All rights reserved.<BR>
# SPDX-License-Identifier: BSD-2-Clause-Patent
##
import logging
import os
import shutil
import subprocess
from pathlib import Path

from edk2toolext.environment.uefi_build import UefiBuilder
from edk2toolext.invocables.edk2_ci_setup import CiSetupSettingsManager
from edk2toolext.invocables.edk2_platform_build import BuildSettingsManager
from edk2toolext.invocables.edk2_setup import SetupSettingsManager
from edk2toolext.invocables.edk2_update import UpdateSettingsManager


class CommonPlatform:
    """Settings that the build, setup and update steps share."""

    PackagesSupported = ("Platform/Qemu/RiscVServerRef",)
    ArchSupported = ("RISCV64",)
    TargetsSupported = ("DEBUG", "RELEASE", "NOOPT")
    Scopes = ("riscvserverref", "edk2-build")
    Dsc = "Platform/Qemu/RiscVServerRef/RiscVServerRef.dsc"
    WorkspaceRoot = str(Path(__file__).resolve().parents[3])

    # KEY: these have to be inside the workspace. Stuart finds the tools and plugins of edk2 only there.
    Dependencies = (
        {
            "Path": "EDK2",
            "Url": "https://github.com/tianocore/edk2.git",
            "Branch": "master",
            "Recurse": {"CIFile": ".pytool/CISettings.py"},
        },
        {
            "Path": "edk2-non-osi",
            "Url": "https://github.com/tianocore/edk2-non-osi.git",
            "Branch": "master",
            "Recurse": False,
        },
    )

    @classmethod
    def PackagesPath(cls):
        return [dependency["Path"] for dependency in cls.Dependencies]


class SettingsManager(CiSetupSettingsManager, UpdateSettingsManager, SetupSettingsManager):
    """Settings for stuart_ci_setup, stuart_setup and stuart_update."""

    def GetDependencies(self):
        # NOTE: stuart writes into these dictionaries
        return [dict(dependency) for dependency in CommonPlatform.Dependencies]

    def GetPackagesSupported(self):
        return CommonPlatform.PackagesSupported

    def GetArchitecturesSupported(self):
        return CommonPlatform.ArchSupported

    def GetTargetsSupported(self):
        return CommonPlatform.TargetsSupported

    def GetRequiredSubmodules(self):
        # NOTE: this repository has none. stuart_ci_setup gets those that edk2 needs.
        return ()

    def SetArchitectures(self, list_of_requested_architectures):
        unsupported = set(list_of_requested_architectures) - set(CommonPlatform.ArchSupported)
        if unsupported:
            raise ValueError(f"Unsupported architecture: {' '.join(sorted(unsupported))}")
        self.ActualArchitectures = list_of_requested_architectures

    def GetWorkspaceRoot(self):
        return CommonPlatform.WorkspaceRoot

    def GetPackagesPath(self):
        return CommonPlatform.PackagesPath()

    def GetActiveScopes(self):
        return CommonPlatform.Scopes


class PlatformBuilder(UefiBuilder, BuildSettingsManager):
    """Settings and steps for stuart_build."""

    FlashSize = 32 * 1024 * 1024
    BootMarker = "RISCV-SERVER-REF BOOT SUCCESS"
    AcpiTables = ("FACP", "APIC", "RHCT", "SPCR", "MCFG", "RIMT", "DSDT")

    def GetWorkspaceRoot(self):
        return CommonPlatform.WorkspaceRoot

    def GetPackagesPath(self):
        return CommonPlatform.PackagesPath()

    def GetActiveScopes(self):
        return CommonPlatform.Scopes

    def GetName(self):
        return "RiscVServerRef"

    def GetLoggingLevel(self, loggerType):
        return logging.INFO if loggerType == "con" else logging.DEBUG

    def SetPlatformEnv(self):
        self.env.SetValue("PRODUCT_NAME", "RiscVServerRef", "Platform Hardcoded")
        self.env.SetValue("ACTIVE_PLATFORM", CommonPlatform.Dsc, "Platform Hardcoded")
        self.env.SetValue("TARGET_ARCH", "RISCV64", "Platform Hardcoded")
        self.env.SetValue("TOOL_CHAIN_TAG", "GCC", "Platform Default")
        self.env.SetValue("DISABLE_DEBUG_MACRO_CHECK", "TRUE", "Platform Default")
        self.env.SetValue("QEMU_PATH", "qemu-system-riscv64", "Platform Default")
        self.env.SetValue("QEMU_TIMEOUT", "300", "Platform Default")
        return 0

    def PlatformPostBuild(self):
        """Pad the images to the size of a flash device, which QEMU requires."""
        fv = Path(self.env.GetValue("BUILD_OUTPUT_BASE")) / "FV"
        for name in ("CODE", "VARS"):
            image = fv / f"RISCV_SERVER_REF_{name}.fd"
            if image.stat().st_size > self.FlashSize:
                logging.error("%s is larger than the flash device", image)
                return 1
            shutil.copyfile(image, fv / f"QEMU_{name}.fd")
            os.truncate(fv / f"QEMU_{name}.fd", self.FlashSize)
        return 0

    def FlashRomImage(self):
        """Boot to the UEFI Shell in QEMU and check that the ACPI tables are there."""
        output = Path(self.env.GetValue("BUILD_OUTPUT_BASE"))
        run = output / "QemuRun"
        shutil.rmtree(run, ignore_errors=True)
        disk = run / "disk"
        disk.mkdir(parents=True)
        # KEY: a fresh variable store for each run, so that no run depends on the one before
        shutil.copyfile(output / "FV" / "QEMU_VARS.fd", run / "VARS.fd")
        commands = ["@echo -off", "acpiview -l", f"echo {self.BootMarker}", "reset -s", ""]
        (disk / "startup.nsh").write_bytes("\r\n".join(commands).encode())
        serial = run / "serial.log"

        args = [
            self.env.GetValue("QEMU_PATH"), "-M", "riscv-server-ref,pflash0=code,pflash1=vars",
            "-smp", "4", "-m", "4G", "-display", "none", "-monitor", "none", "-serial", f"file:{serial}",
            "-blockdev", f"node-name=code,driver=file,read-only=on,filename={output / 'FV' / 'QEMU_CODE.fd'}",
            "-blockdev", f"node-name=vars,driver=file,filename={run / 'VARS.fd'}",
            "-drive", f"file=fat:rw:{disk},format=raw,if=none,id=hd0", "-device", "nvme,drive=hd0,serial=hd0",
        ]  # fmt: skip
        if self.env.GetValue("QEMU_BIOS"):
            args += ["-bios", self.env.GetValue("QEMU_BIOS")]

        logging.info("Running %s", " ".join(args))
        try:
            ret = subprocess.run(args, timeout=int(self.env.GetValue("QEMU_TIMEOUT"))).returncode
        except subprocess.TimeoutExpired:
            logging.error("QEMU did not end in time, see %s", serial)
            return 1
        if ret != 0:
            logging.error("QEMU ended with %d, see %s", ret, serial)
            return ret

        log = serial.read_text(errors="replace")
        missing = [name for name in (self.BootMarker, *self.AcpiTables) if name not in log]
        if missing:
            logging.error("Not found in %s: %s", serial, ", ".join(missing))
            return 1
        logging.info("Boot test passed")
        return 0
