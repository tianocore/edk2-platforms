/** @file
  SMBIOS platform driver for the BOSC Xiangshan Kunminghu platform.

  Provides the platform-specific SMBIOS content and delegates the common
  table plumbing to RiscVSmbiosLib.

  Produces:
    Type 0/1/2/3/4/13/16/17/19/32 - common tables via RiscVSmbiosLib
    Type 8  - Port connector (console UART), platform-specific

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>

#include <Library/RiscVSmbiosLib.h>

//
// Platform-specific strings for the common tables. Fields left NULL are
// reported as "Not Specified".
//
STATIC RISCV_SMBIOS_PLATFORM_INFO  mKmhSmbiosInfo = {
  // Type 0: BIOS Information.
  .BiosVendor      = "BOSC",
  .BiosVersion     = "Kunminghu EDK II",
  .BiosReleaseDate = "12/11/2026",
  // Type 1: System Information.
  .SystemManufacturer = "BOSC",
  .SystemProductName  = "Kunminghu Virtual Platform",
  .SystemVersion      = "1.0",
  .SystemFamily       = "Kunminghu",
  // Type 2: Baseboard Information.
  .BoardManufacturer      = "BOSC",
  .BoardProductName       = "Kunminghu",
  .BoardVersion           = "1.0",
  .BoardLocationInChassis = "Motherboard",
  // Type 3: System Enclosure.
  .ChassisManufacturer = "BOSC",
  .ChassisVersion      = "1.0",
  // Type 4: Processor Information.
  .ProcessorSocket       = "Socket 0",
  .ProcessorManufacturer = "BOSC",
  .ProcessorVersion      = "BOSC Kunminghu V2",
  .ProcessorSocketType   = "Socket",
  // Type 17: Memory Device.
  .MemoryDeviceLocator = "DIMM0",
  .MemoryBankLocator   = "Bank 0",
  .MemoryManufacturer  = "BOSC",
  // Type 13: BIOS Language (NULL => "en|US|iso8859-1").
  .BiosLanguage = NULL
};

//
// Type 8: console UART connector.
//
STATIC SMBIOS_TABLE_TYPE8  mKmhType8 = {
  .Hdr                          = { SMBIOS_TYPE_PORT_CONNECTOR_INFORMATION, sizeof (SMBIOS_TABLE_TYPE8), 0 },
  .InternalReferenceDesignator  = 1,
  .InternalConnectorType        = PortConnectorTypeNone,
  .ExternalReferenceDesignator  = 2,
  .ExternalConnectorType        = PortConnectorTypeDB9Male,
  .PortType                     = PortTypeSerial16550ACompatible
};

STATIC CONST CHAR8 *mKmhType8Strings[] = {
  "UART0", "COM1", NULL
};

/**
  Driver entry point.
**/
EFI_STATUS
EFIAPI
SmbiosPlatformDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  //
  // Common tables (Type 0/1/2/3/4/13/16/17/19/32).
  //
  Status = RiscVSmbiosInstallCommonTables (&mKmhSmbiosInfo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 8: console UART connector.
  //
  return RiscVSmbiosAddRecord (
           (EFI_SMBIOS_TABLE_HEADER *)&mKmhType8,
           mKmhType8Strings,
           NULL
           );
}
