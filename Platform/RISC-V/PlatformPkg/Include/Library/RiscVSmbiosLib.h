/** @file
  RISC-V SMBIOS Library.

  Provides the SMBIOS plumbing shared by RISC-V platforms: adding formatted
  records with their string sets, and installing the standard set of platform
  SMBIOS tables (Type 0/1/2/3/4/13/16/17/19/32) filled in from the platform
  description.

  The DRAM window is discovered from the resource descriptor HOBs and the hart
  count from the device tree, so a platform only provides its descriptive
  strings plus any platform-specific records (such as Type 8).

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef RISCV_SMBIOS_LIB_H_
#define RISCV_SMBIOS_LIB_H_

#include <Uefi.h>
#include <IndustryStandard/SmBios.h>
#include <Protocol/Smbios.h>

///
/// Platform-specific strings for the common SMBIOS tables. Fields left NULL
/// are reported as "Not Specified".
///
typedef struct {
  //
  // Type 0: BIOS Information.
  //
  CONST CHAR8    *BiosVendor;
  CONST CHAR8    *BiosVersion;
  CONST CHAR8    *BiosReleaseDate;
  //
  // Type 1: System Information.
  //
  CONST CHAR8    *SystemManufacturer;
  CONST CHAR8    *SystemProductName;
  CONST CHAR8    *SystemVersion;
  CONST CHAR8    *SystemSerialNumber;
  CONST CHAR8    *SystemSkuNumber;
  CONST CHAR8    *SystemFamily;
  //
  // Type 2: Baseboard Information.
  //
  CONST CHAR8    *BoardManufacturer;
  CONST CHAR8    *BoardProductName;
  CONST CHAR8    *BoardVersion;
  CONST CHAR8    *BoardSerialNumber;
  CONST CHAR8    *BoardAssetTag;
  CONST CHAR8    *BoardLocationInChassis;
  //
  // Type 3: System Enclosure.
  //
  CONST CHAR8    *ChassisManufacturer;
  CONST CHAR8    *ChassisVersion;
  CONST CHAR8    *ChassisSerialNumber;
  CONST CHAR8    *ChassisAssetTag;
  //
  // Type 4: Processor Information.
  //
  CONST CHAR8    *ProcessorSocket;
  CONST CHAR8    *ProcessorManufacturer;
  CONST CHAR8    *ProcessorVersion;
  CONST CHAR8    *ProcessorSerialNumber;
  CONST CHAR8    *ProcessorAssetTag;
  CONST CHAR8    *ProcessorPartNumber;
  CONST CHAR8    *ProcessorSocketType;
  //
  // Type 17: Memory Device.
  //
  CONST CHAR8    *MemoryDeviceLocator;
  CONST CHAR8    *MemoryBankLocator;
  CONST CHAR8    *MemoryManufacturer;
  CONST CHAR8    *MemorySerialNumber;
  CONST CHAR8    *MemoryAssetTag;
  CONST CHAR8    *MemoryPartNumber;
  CONST CHAR8    *MemoryFirmwareVersion;
  //
  // Type 13: BIOS Language Information. NULL reports the default language
  // string "en|US|iso8859-1".
  //
  CONST CHAR8    *BiosLanguage;
} RISCV_SMBIOS_PLATFORM_INFO;

/**
  Append an SMBIOS record (formatted area plus its string set) to the SMBIOS
  protocol.

  This is the building block for platform-specific records that are not part
  of the common set installed by RiscVSmbiosInstallCommonTables(). The SMBIOS
  protocol is located internally.

  @param[in]  Template  The formatted record template.
  @param[in]  Strings   NULL-terminated array of strings referenced by the
                        template.
  @param[out] Handle    If not NULL, receives the handle assigned to the
                        record by the SMBIOS protocol.

  @retval EFI_SUCCESS           The record was added.
  @retval EFI_NOT_FOUND         The SMBIOS protocol is not available.
  @retval EFI_OUT_OF_RESOURCES  Could not allocate the record buffer.
  @retval Others                The SMBIOS protocol rejected the record.
**/
EFI_STATUS
EFIAPI
RiscVSmbiosAddRecord (
  IN  EFI_SMBIOS_TABLE_HEADER  *Template,
  IN  CONST CHAR8 * CONST      *Strings,
  OUT EFI_SMBIOS_HANDLE        *Handle OPTIONAL
  );

/**
  Install the common set of platform SMBIOS tables.

  Installs Type 0 (BIOS), Type 1 (System), Type 3 (Chassis), Type 2 (Baseboard,
  linked to the chassis handle), Type 4 (Processor, one core/thread per hart),
  Type 13 (BIOS Language), Type 16 (Physical Memory Array), Type 17 (Memory
  Device), Type 19 (Memory Array Mapped Address) and Type 32 (System Boot
  Information).

  The DRAM window is discovered from the resource descriptor HOBs and the hart
  count from the device tree. The SMBIOS protocol is located internally.

  @param[in]  Info    Platform-specific strings for the common tables.

  @retval EFI_SUCCESS    All common records were installed.
  @retval EFI_NOT_FOUND  The SMBIOS protocol is not available.
  @retval Others         A record could not be added.
**/
EFI_STATUS
EFIAPI
RiscVSmbiosInstallCommonTables (
  IN CONST RISCV_SMBIOS_PLATFORM_INFO *Info
  );

#endif
