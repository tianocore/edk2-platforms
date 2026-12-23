/** @file
  SMBIOS platform driver for the BOSC Xiangshan Kunminghu platform.

  Produces:
    Type 0  - BIOS information (firmware ROM)
    Type 1  - System information
    Type 2  - Base board
    Type 3  - Chassis
    Type 4  - Processor (one socket, one core/thread per hart)
    Type 8  - Port connector (console UART)
    Type 16 - Physical memory array (DRAM)
    Type 17 - Memory device (DRAM)
    Type 19 - Memory array mapped address (DRAM window)
    Type 32 - System boot information

  CLINT, APLIC and IMSIC have no SMBIOS representation; they are described in
  ACPI (RHCT/MADT/DSDT).

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>

#include <Protocol/FdtClient.h>
#include <Protocol/Smbios.h>

#include <IndustryStandard/SmBios.h>

#define KMH_SMBIOS_DRAM_BASE  0x80000000ULL

STATIC SMBIOS_TABLE_TYPE0  mKmhType0 = {
  .Hdr                = { SMBIOS_TYPE_BIOS_INFORMATION, sizeof (SMBIOS_TABLE_TYPE0), 0 },
  .Vendor             = 1,
  .BiosVersion        = 2,
  .BiosSegment        = 0,
  .BiosReleaseDate    = 3,
  .BiosSize           = 0,     // 0 => 64 KB
  .SystemBiosMajorRelease = 0,
  .SystemBiosMinorRelease = 0,
  .EmbeddedControllerFirmwareMajorRelease = 0xFF,
  .EmbeddedControllerFirmwareMinorRelease = 0xFF
};

STATIC SMBIOS_TABLE_TYPE1  mKmhType1 = {
  .Hdr           = { SMBIOS_TYPE_SYSTEM_INFORMATION, sizeof (SMBIOS_TABLE_TYPE1), 0 },
  .Manufacturer  = 1,
  .ProductName   = 2,
  .Version       = 3,
  .SerialNumber  = 4,
  .WakeUpType    = SystemWakeupTypePowerSwitch,
  .SKUNumber     = 5,
  .Family        = 6
};

STATIC SMBIOS_TABLE_TYPE2  mKmhType2 = {
  .Hdr             = { SMBIOS_TYPE_BASEBOARD_INFORMATION, sizeof (SMBIOS_TABLE_TYPE2), 0 },
  .Manufacturer    = 1,
  .ProductName     = 2,
  .Version         = 3,
  .SerialNumber    = 4,
  .AssetTag        = 5,
  .FeatureFlag     = { 1, 0, 0, 1, 0, 0 },  // motherboard, replaceable
  .LocationInChassis = 6,
  .ChassisHandle   = 0,
  .BoardType       = BaseBoardTypeMotherBoard,
  .NumberOfContainedObjectHandles = 0
};

STATIC SMBIOS_TABLE_TYPE3  mKmhType3 = {
  .Hdr               = { SMBIOS_TYPE_SYSTEM_ENCLOSURE, sizeof (SMBIOS_TABLE_TYPE3), 0 },
  .Manufacturer      = 1,
  .Type              = MiscChassisTypeOther,
  .Version           = 2,
  .SerialNumber      = 3,
  .AssetTag          = 4,
  .BootupState       = ChassisStateSafe,
  .PowerSupplyState  = ChassisStateSafe,
  .ThermalState      = ChassisStateSafe,
  .SecurityStatus    = ChassisSecurityStatusNone
};

STATIC SMBIOS_TABLE_TYPE4  mKmhType4 = {
  .Hdr                     = { SMBIOS_TYPE_PROCESSOR_INFORMATION, sizeof (SMBIOS_TABLE_TYPE4), 0 },
  .Socket                  = 1,
  .ProcessorType           = CentralProcessor,
  .ProcessorFamily         = ProcessorFamilyIndicatorFamily2,
  .ProcessorManufacturer   = 2,
  .ProcessorVersion        = 3,
  .ExternalClock           = 0,
  .MaxSpeed                = 0,
  .CurrentSpeed            = 0,
  .Status                  = 0x41,   // socket populated, CPU enabled
  .ProcessorUpgrade        = ProcessorUpgradeOther,
  .L1CacheHandle           = 0xFFFF,
  .L2CacheHandle           = 0xFFFF,
  .L3CacheHandle           = 0xFFFF,
  .SerialNumber            = 4,
  .AssetTag                = 5,
  .PartNumber              = 6,
  .ProcessorCharacteristics = 0x0004, // 64-bit capable
  .ProcessorFamily2        = ProcessorFamilyRiscVRV64,
  .SocketType              = 7
};

STATIC SMBIOS_TABLE_TYPE8  mKmhType8 = {
  .Hdr                        = { SMBIOS_TYPE_PORT_CONNECTOR_INFORMATION, sizeof (SMBIOS_TABLE_TYPE8), 0 },
  .InternalReferenceDesignator = 1,
  .InternalConnectorType      = PortConnectorTypeNone,
  .ExternalReferenceDesignator = 2,
  .ExternalConnectorType      = PortConnectorTypeDB9Male,
  .PortType                   = PortTypeSerial16550ACompatible
};

STATIC SMBIOS_TABLE_TYPE16  mKmhType16 = {
  .Hdr                        = { SMBIOS_TYPE_PHYSICAL_MEMORY_ARRAY, sizeof (SMBIOS_TABLE_TYPE16), 0 },
  .Location                   = MemoryArrayLocationSystemBoard,
  .Use                        = MemoryArrayUseSystemMemory,
  .MemoryErrorCorrection      = MemoryErrorCorrectionNone,
  .MaximumCapacity            = 0,
  .MemoryErrorInformationHandle = 0xFFFE,
  .NumberOfMemoryDevices      = 1,
  .ExtendedMaximumCapacity    = 0
};

STATIC SMBIOS_TABLE_TYPE17  mKmhType17 = {
  .Hdr                        = { SMBIOS_TYPE_MEMORY_DEVICE, sizeof (SMBIOS_TABLE_TYPE17), 0 },
  .MemoryArrayHandle          = 0,
  .MemoryErrorInformationHandle = 0xFFFE,
  .TotalWidth                 = 0,
  .DataWidth                  = 0,
  .Size                       = 0,
  .FormFactor                 = MemoryFormFactorOther,
  .DeviceSet                  = 0,
  .DeviceLocator              = 1,
  .BankLocator                = 2,
  .MemoryType                 = MemoryTypeDram,
  .Speed                      = 0,
  .Manufacturer               = 3,
  .SerialNumber               = 4,
  .AssetTag                   = 5,
  .PartNumber                 = 6,
  .Attributes                 = 0,
  .ExtendedSize               = 0,
  .MemoryTechnology           = MemoryTechnologyDram,
  .FirmwareVersion            = 7
};

STATIC SMBIOS_TABLE_TYPE19  mKmhType19 = {
  .Hdr              = { SMBIOS_TYPE_MEMORY_ARRAY_MAPPED_ADDRESS, sizeof (SMBIOS_TABLE_TYPE19), 0 },
  .PartitionWidth   = 1
};

STATIC SMBIOS_TABLE_TYPE32  mKmhType32 = {
  .Hdr        = { SMBIOS_TYPE_SYSTEM_BOOT_INFORMATION, sizeof (SMBIOS_TABLE_TYPE32), 0 },
  .BootStatus = BootInformationStatusNoError
};

STATIC CONST CHAR8 *mKmhType0Strings[] = {
  "BOSC", "Kunminghu EDK II", "12/11/2026", NULL
};

STATIC CONST CHAR8 *mKmhType1Strings[] = {
  "BOSC", "Kunminghu Virtual Platform", "1.0", "Not Specified",
  "Not Specified", "Kunminghu", NULL
};

STATIC CONST CHAR8 *mKmhType2Strings[] = {
  "BOSC", "Kunminghu", "1.0", "Not Specified", "Not Specified", "Motherboard", NULL
};

STATIC CONST CHAR8 *mKmhType3Strings[] = {
  "BOSC", "1.0", "Not Specified", "Not Specified", NULL
};

STATIC CONST CHAR8 *mKmhType4Strings[] = {
  "Socket 0", "BOSC", "BOSC Kunminghu V2", "Not Specified",
  "Not Specified", "Not Specified", "Socket", NULL
};

STATIC CONST CHAR8 *mKmhType8Strings[] = {
  "UART0", "COM1", NULL
};

STATIC CONST CHAR8 *mKmhType17Strings[] = {
  "DIMM0", "Bank 0", "BOSC", "Not Specified", "Not Specified",
  "Not Specified", "Not Specified", NULL
};

STATIC CONST CHAR8 *mKmhEmptyStrings[] = {
  NULL
};

/**
  Append an SMBIOS record (formatted area plus its strings) to the protocol.

  If Handle is not NULL it receives the handle assigned by the SMBIOS
  protocol.
**/
STATIC
EFI_STATUS
KmhAddSmbiosRecord (
  IN  EFI_SMBIOS_PROTOCOL        *Smbios,
  IN  EFI_SMBIOS_TABLE_HEADER    *Template,
  IN  CONST CHAR8 * CONST  *Strings,
  OUT EFI_SMBIOS_HANDLE    *Handle OPTIONAL
  )
{
  EFI_STATUS         Status;
  UINTN              Index;
  UINTN              StringSize;
  UINTN              Size;
  CHAR8              *Buffer;
  CHAR8              *Ptr;
  EFI_SMBIOS_HANDLE  SmbiosHandle;

  StringSize = 0;
  for (Index = 0; Strings[Index] != NULL; Index++) {
    StringSize += AsciiStrLen (Strings[Index]) + 1;
  }

  //
  // Formatted area + strings + terminating double NUL.
  //
  Size   = Template->Length + StringSize + 1;
  Buffer = AllocateZeroPool (Size);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  CopyMem (Buffer, Template, Template->Length);
  Ptr = Buffer + Template->Length;
  for (Index = 0; Strings[Index] != NULL; Index++) {
    AsciiStrCpyS (Ptr, Size - (UINTN)(Ptr - Buffer), Strings[Index]);
    Ptr += AsciiStrLen (Strings[Index]) + 1;
  }

  SmbiosHandle = SMBIOS_HANDLE_PI_RESERVED;
  Status       = Smbios->Add (
                          Smbios,
                          NULL,
                          &SmbiosHandle,
                          (EFI_SMBIOS_TABLE_HEADER *)Buffer
                          );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: type %u failed: %r\n", __func__, Template->Type, Status));
  } else if (Handle != NULL) {
    *Handle = SmbiosHandle;
  }

  FreePool (Buffer);
  return Status;
}

/**
  Locate the DRAM window from the resource descriptor HOBs.
**/
STATIC
VOID
KmhGetDramRange (
  OUT UINT64  *Base,
  OUT UINT64  *Size
  )
{
  EFI_HOB_RESOURCE_DESCRIPTOR  *Resource;
  EFI_HOB_GENERIC_HEADER       *Hob;

  *Base = KMH_SMBIOS_DRAM_BASE;
  *Size = 0;

  for (Hob = GetHobList (); !END_OF_HOB_LIST (Hob); Hob = GET_NEXT_HOB (Hob)) {
    if (Hob->HobType != EFI_HOB_TYPE_RESOURCE_DESCRIPTOR) {
      continue;
    }

    Resource = (EFI_HOB_RESOURCE_DESCRIPTOR *)Hob;
    if (Resource->ResourceType != EFI_RESOURCE_SYSTEM_MEMORY) {
      continue;
    }

    if (Resource->PhysicalStart < KMH_SMBIOS_DRAM_BASE) {
      continue;
    }

    if (*Size == 0) {
      *Base = Resource->PhysicalStart;
    }

    *Size += Resource->ResourceLength;
  }
}

/**
  Count the enabled harts from the device tree.
**/
STATIC
UINT32
KmhGetHartCount (
  VOID
  )
{
  EFI_STATUS           Status;
  FDT_CLIENT_PROTOCOL  *FdtClient;
  INT32                Node;
  UINT32               Count;

  Status = gBS->LocateProtocol (&gFdtClientProtocolGuid, NULL, (VOID **)&FdtClient);
  if (EFI_ERROR (Status)) {
    return 1;
  }

  Count  = 0;
  Status = FdtClient->FindCompatibleNode (FdtClient, "riscv", &Node);
  while (!EFI_ERROR (Status)) {
    Count++;
    Status = FdtClient->FindNextCompatibleNode (FdtClient, "riscv", Node, &Node);
  }

  return (Count == 0) ? 1 : Count;
}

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
  EFI_STATUS           Status;
  EFI_SMBIOS_PROTOCOL  *Smbios;
  EFI_SMBIOS_HANDLE    ChassisHandle;
  EFI_SMBIOS_HANDLE    MemoryArrayHandle;
  SMBIOS_TABLE_TYPE2   Type2;
  SMBIOS_TABLE_TYPE4   Type4;
  SMBIOS_TABLE_TYPE16  Type16;
  SMBIOS_TABLE_TYPE17  Type17;
  SMBIOS_TABLE_TYPE19  Type19;
  UINT32               HartCount;
  UINT64               DramBase;
  UINT64               DramSize;
  UINT64               DramMb;
  UINT64               DramKb;
  UINT64               LastByte;

  Status = gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: EFI_SMBIOS_PROTOCOL not found: %r\n", __func__, Status));
    return Status;
  }

  KmhGetDramRange (&DramBase, &DramSize);
  HartCount = KmhGetHartCount ();
  DramMb    = DramSize / SIZE_1MB;
  DramKb    = DramSize / SIZE_1KB;

  //
  // Type 0: BIOS (firmware ROM) information.
  //
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mKmhType0, mKmhType0Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 1.
  //
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mKmhType1, mKmhType1Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 3 then Type 2, which references the chassis handle.
  //
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mKmhType3, mKmhType3Strings, &ChassisHandle);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  CopyMem (&Type2, &mKmhType2, sizeof (Type2));
  Type2.ChassisHandle = ChassisHandle;
  Type2.Hdr.Length    = (UINT8)OFFSET_OF (SMBIOS_TABLE_TYPE2, ContainedObjectHandles);
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type2, mKmhType2Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 4: one socket with one core and one thread per hart.
  //
  CopyMem (&Type4, &mKmhType4, sizeof (Type4));
  Type4.CoreCount         = (UINT8)MIN (HartCount, 0xFFU);
  Type4.EnabledCoreCount  = Type4.CoreCount;
  Type4.ThreadCount       = Type4.CoreCount;
  Type4.CoreCount2        = (UINT16)MIN (HartCount, 0xFFFFU);
  Type4.EnabledCoreCount2 = Type4.CoreCount2;
  Type4.ThreadCount2      = Type4.CoreCount2;
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type4, mKmhType4Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 8: console UART connector.
  //
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mKmhType8, mKmhType8Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 16: physical memory array.
  //
  CopyMem (&Type16, &mKmhType16, sizeof (Type16));
  if (DramKb > 0xFFFFFFFFULL) {
    Type16.MaximumCapacity         = 0x80000000;
    Type16.ExtendedMaximumCapacity = DramSize;
  } else {
    Type16.MaximumCapacity = (UINT32)DramKb;
  }

  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type16, mKmhEmptyStrings, &MemoryArrayHandle);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 17: memory device.
  //
  CopyMem (&Type17, &mKmhType17, sizeof (Type17));
  Type17.MemoryArrayHandle = MemoryArrayHandle;
  if (DramMb > 0x7FFFULL) {
    Type17.Size         = 0x7FFF;
    Type17.ExtendedSize = (UINT32)MIN (DramMb, 0xFFFFFFFFULL);
  } else {
    Type17.Size = (UINT16)DramMb;
  }

  Type17.VolatileSize = DramSize;
  Type17.LogicalSize  = DramSize;
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type17, mKmhType17Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 19: memory array mapped address for the DRAM window.
  //
  CopyMem (&Type19, &mKmhType19, sizeof (Type19));
  LastByte = (DramSize != 0) ? (DramBase + DramSize - 1) : DramBase;
  if ((DramSize != 0) && (LastByte / SIZE_1KB <= 0xFFFFFFFFULL)) {
    Type19.StartingAddress = (UINT32)(DramBase / SIZE_1KB);
    Type19.EndingAddress   = (UINT32)(LastByte / SIZE_1KB);
  } else {
    Type19.StartingAddress = 0xFFFFFFFF;
    Type19.EndingAddress   = 0xFFFFFFFF;
  }

  Type19.MemoryArrayHandle       = MemoryArrayHandle;
  Type19.ExtendedStartingAddress = DramBase;
  Type19.ExtendedEndingAddress   = LastByte;
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type19, mKmhEmptyStrings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 32: boot status.
  //
  Status = KmhAddSmbiosRecord (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mKmhType32, mKmhEmptyStrings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return EFI_SUCCESS;
}