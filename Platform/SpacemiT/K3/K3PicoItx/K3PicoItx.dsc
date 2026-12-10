## @file
# RISC-V EFI on SpacemiT K3 Pico-ITX RISC-V platform
#
# Copyright (c) 2026, SpacemiT Co., Ltd. All rights reserved.<BR>
# SPDX-License-Identifier: BSD-2-Clause-Patent
##

[Defines]
  PLATFORM_NAME                  = K3PicoItx
  PLATFORM_GUID                  = 49B63E67-F58C-4C86-A660-27131654255D
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x0001001c
  OUTPUT_DIRECTORY               = Build/$(PLATFORM_NAME)
  SUPPORTED_ARCHITECTURES        = RISCV64
  BUILD_TARGETS                  = DEBUG|RELEASE|NOOPT
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = Platform/SpacemiT/K3/K3PicoItx/K3PicoItx.fdf
  DEFINE DEBUG_ON_SERIAL_PORT    = TRUE
  DEFINE RISCV_PEI_BOOTING       = FALSE

[BuildOptions]
  GCC:RELEASE_*_*_CC_FLAGS       = -DMDEPKG_NDEBUG
  GCC:*_*_*_DLINK_FLAGS          = -z common-page-size=0x1000

[SkuIds]
  0|DEFAULT

!include Silicon/RISC-V/RiscV.dsc.inc

[LibraryClasses]
  # Required by LogoDxe included via RiscV.dsc.inc.
  BmpSupportLib|MdeModulePkg/Library/BaseBmpSupportLib/BaseBmpSupportLib.inf

[PcdsFixedAtBuild]
  # Reserve a 32 MiB temporary RAM window for SEC heap and stack.
  gUefiRiscVPlatformPkgTokenSpaceGuid.PcdTemporaryRamBase64|0x122000000
  gUefiRiscVPlatformPkgTokenSpaceGuid.PcdTemporaryRamSize|0x02000000
  gEfiMdeModulePkgTokenSpaceGuid.PcdEmuVariableNvModeEnable|TRUE
  gEfiMdeModulePkgTokenSpaceGuid.PcdResetOnMemoryTypeInformationChange|FALSE
  gEfiMdeModulePkgTokenSpaceGuid.PcdVariableStoreSize|0xE000
  gEfiMdeModulePkgTokenSpaceGuid.PcdMaxVariableSize|0x2000
!if $(TARGET) == RELEASE
  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000000
!else
  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000047
!endif
  gEfiMdePkgTokenSpaceGuid.PcdDebugPropertyMask|0x27
  # K3 uses Sv39. Enable CMO (bit 0), Sstc (bit 1), and Svpbmt (bit 2);
  # Zkr (bit 3) is not implemented on K3.
  gUefiCpuPkgTokenSpaceGuid.PcdCpuRiscVMmuMaxSatpMode|8
  gEfiMdePkgTokenSpaceGuid.PcdRiscVFeatureOverride|0x07

[PcdsDynamicDefault]
  gEfiMdePkgTokenSpaceGuid.PcdPlatformBootTimeOut|0
