/** @file
  RISC-V SMBIOS Library.

  Provides the SMBIOS plumbing shared by RISC-V platforms: adding formatted
  records with their string sets, and installing the standard set of platform
  SMBIOS tables (Type 0/1/2/3/4/13/16/17/19/32) filled in from the platform
  description.

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/RiscVSmbiosLib.h>
#include <Library/UefiBootServicesTableLib.h>

#include <Protocol/FdtClient.h>

#include <IndustryStandard/SmBios.h>

#define RISCV_SMBIOS_NOT_SPECIFIED  "Not Specified"

STATIC CONST SMBIOS_TABLE_TYPE0  mSmbiosType0 = {
  .Hdr                                      = { SMBIOS_TYPE_BIOS_INFORMATION, sizeof (SMBIOS_TABLE_TYPE0), 0 },
  .Vendor                                   = 1,
  .BiosVersion                              = 2,
  .BiosSegment                              = 0,
  .BiosReleaseDate                          = 3,
  .BiosSize                                 = 0,     // 0 => 64 KB
  .SystemBiosMajorRelease                   = 0,
  .SystemBiosMinorRelease                   = 0,
  .EmbeddedControllerFirmwareMajorRelease   = 0xFF,
  .EmbeddedControllerFirmwareMinorRelease   = 0xFF
};

STATIC CONST SMBIOS_TABLE_TYPE1  mSmbiosType1 = {
  .Hdr           = { SMBIOS_TYPE_SYSTEM_INFORMATION, sizeof (SMBIOS_TABLE_TYPE1), 0 },
  .Manufacturer  = 1,
  .ProductName   = 2,
  .Version       = 3,
  .SerialNumber  = 4,
  .WakeUpType    = SystemWakeupTypePowerSwitch,
  .SKUNumber     = 5,
  .Family        = 6
};

STATIC CONST SMBIOS_TABLE_TYPE2  mSmbiosType2 = {
  .Hdr                            = { SMBIOS_TYPE_BASEBOARD_INFORMATION, sizeof (SMBIOS_TABLE_TYPE2), 0 },
  .Manufacturer                   = 1,
  .ProductName                    = 2,
  .Version                        = 3,
  .SerialNumber                   = 4,
  .AssetTag                       = 5,
  .FeatureFlag                    = { 1, 0, 0, 1, 0, 0 },  // motherboard, replaceable
  .LocationInChassis              = 6,
  .ChassisHandle                  = 0,
  .BoardType                      = BaseBoardTypeMotherBoard,
  .NumberOfContainedObjectHandles = 0
};

STATIC CONST SMBIOS_TABLE_TYPE3  mSmbiosType3 = {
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

STATIC CONST SMBIOS_TABLE_TYPE4  mSmbiosType4 = {
  .Hdr                      = { SMBIOS_TYPE_PROCESSOR_INFORMATION, sizeof (SMBIOS_TABLE_TYPE4), 0 },
  .Socket                   = 1,
  .ProcessorType            = CentralProcessor,
  .ProcessorFamily          = ProcessorFamilyIndicatorFamily2,
  .ProcessorManufacturer    = 2,
  .ProcessorVersion         = 3,
  .ExternalClock            = 0,
  .MaxSpeed                 = 0,
  .CurrentSpeed             = 0,
  .Status                   = 0x41,   // socket populated, CPU enabled
  .ProcessorUpgrade         = ProcessorUpgradeOther,
  .L1CacheHandle            = 0xFFFF,
  .L2CacheHandle            = 0xFFFF,
  .L3CacheHandle            = 0xFFFF,
  .SerialNumber             = 4,
  .AssetTag                 = 5,
  .PartNumber               = 6,
  .ProcessorCharacteristics = 0x0004, // 64-bit capable
  .ProcessorFamily2         = ProcessorFamilyRiscVRV64,
  .SocketType               = 7
};

STATIC CONST SMBIOS_TABLE_TYPE13  mSmbiosType13 = {
  .Hdr                  = { SMBIOS_TYPE_BIOS_LANGUAGE_INFORMATION, sizeof (SMBIOS_TABLE_TYPE13), 0 },
  .InstallableLanguages = 1,
  .Flags                = 1,   // bit0: the current language is in the list
  .Reserved             = { 0 },
  .CurrentLanguages     = 1
};

STATIC CONST SMBIOS_TABLE_TYPE16  mSmbiosType16 = {
  .Hdr                           = { SMBIOS_TYPE_PHYSICAL_MEMORY_ARRAY, sizeof (SMBIOS_TABLE_TYPE16), 0 },
  .Location                      = MemoryArrayLocationSystemBoard,
  .Use                           = MemoryArrayUseSystemMemory,
  .MemoryErrorCorrection         = MemoryErrorCorrectionNone,
  .MaximumCapacity               = 0,
  .MemoryErrorInformationHandle  = 0xFFFE,
  .NumberOfMemoryDevices         = 1,
  .ExtendedMaximumCapacity       = 0
};

STATIC CONST SMBIOS_TABLE_TYPE17  mSmbiosType17 = {
  .Hdr                            = { SMBIOS_TYPE_MEMORY_DEVICE, sizeof (SMBIOS_TABLE_TYPE17), 0 },
  .MemoryArrayHandle              = 0,
  .MemoryErrorInformationHandle   = 0xFFFE,
  .TotalWidth                     = 0,
  .DataWidth                      = 0,
  .Size                           = 0,
  .FormFactor                     = MemoryFormFactorOther,
  .DeviceSet                      = 0,
  .DeviceLocator                  = 1,
  .BankLocator                    = 2,
  .MemoryType                     = MemoryTypeDram,
  .Speed                          = 0,
  .Manufacturer                   = 3,
  .SerialNumber                   = 4,
  .AssetTag                       = 5,
  .PartNumber                     = 6,
  .Attributes                     = 0,
  .ExtendedSize                   = 0,
  .MemoryTechnology               = MemoryTechnologyDram,
  .FirmwareVersion                = 7
};

STATIC CONST SMBIOS_TABLE_TYPE19  mSmbiosType19 = {
  .Hdr             = { SMBIOS_TYPE_MEMORY_ARRAY_MAPPED_ADDRESS, sizeof (SMBIOS_TABLE_TYPE19), 0 },
  .PartitionWidth  = 1
};

STATIC CONST SMBIOS_TABLE_TYPE32  mSmbiosType32 = {
  .Hdr         = { SMBIOS_TYPE_SYSTEM_BOOT_INFORMATION, sizeof (SMBIOS_TABLE_TYPE32), 0 },
  .BootStatus  = BootInformationStatusNoError
};

STATIC CONST CHAR8  mNotSpecified[] = RISCV_SMBIOS_NOT_SPECIFIED;
STATIC CONST CHAR8  mDefaultBiosLanguage[] = "en|US|iso8859-1";

/**
  Return the given string, or "Not Specified" if it is NULL.

  @param[in]  Str  The string provided by the platform, or NULL.

  @return  The string to report to SMBIOS.
**/
STATIC
CONST CHAR8 *
RiscVSmbiosString (
  IN CONST CHAR8  *Str
  )
{
  return (Str != NULL) ? Str : mNotSpecified;
}

/**
  Locate the DRAM window from the resource descriptor HOBs.
**/
STATIC
VOID
RiscVSmbiosGetDramRange (
  OUT UINT64  *Base,
  OUT UINT64  *Size
  )
{
  EFI_HOB_RESOURCE_DESCRIPTOR  *Resource;
  EFI_HOB_GENERIC_HEADER       *Hob;
  UINT64                       Lowest;

  Lowest = MAX_UINT64;
  *Base  = 0;
  *Size  = 0;

  for (Hob = GetHobList (); !END_OF_HOB_LIST (Hob); Hob = GET_NEXT_HOB (Hob)) {
    if (Hob->HobType != EFI_HOB_TYPE_RESOURCE_DESCRIPTOR) {
      continue;
    }

    Resource = (EFI_HOB_RESOURCE_DESCRIPTOR *)Hob;
    if (Resource->ResourceType != EFI_RESOURCE_SYSTEM_MEMORY) {
      continue;
    }

    if (Resource->PhysicalStart < Lowest) {
      Lowest = Resource->PhysicalStart;
    }

    *Size += Resource->ResourceLength;
  }

  if (*Size != 0) {
    *Base = Lowest;
  }
}

/**
  Count the enabled harts from the device tree.
**/
STATIC
UINT32
RiscVSmbiosGetHartCount (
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
  Locate the SMBIOS protocol.
**/
STATIC
EFI_STATUS
RiscVSmbiosGetProtocol (
  OUT EFI_SMBIOS_PROTOCOL  **Smbios
  )
{
  EFI_STATUS  Status;

  Status = gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)Smbios);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: gEfiSmbiosProtocolGuid not found: %r\n", __func__, Status));
  }

  return Status;
}

/**
  Append an SMBIOS record using an already-located protocol instance.
**/
STATIC
EFI_STATUS
RiscVSmbiosAddRecordInternal (
  IN  EFI_SMBIOS_PROTOCOL      *Smbios,
  IN  EFI_SMBIOS_TABLE_HEADER  *Template,
  IN  CONST CHAR8 * CONST      *Strings,
  OUT EFI_SMBIOS_HANDLE        *Handle OPTIONAL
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

EFI_STATUS
EFIAPI
RiscVSmbiosAddRecord (
  IN  EFI_SMBIOS_TABLE_HEADER  *Template,
  IN  CONST CHAR8 * CONST      *Strings,
  OUT EFI_SMBIOS_HANDLE        *Handle OPTIONAL
  )
{
  EFI_STATUS           Status;
  EFI_SMBIOS_PROTOCOL  *Smbios;

  Status = RiscVSmbiosGetProtocol (&Smbios);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return RiscVSmbiosAddRecordInternal (Smbios, Template, Strings, Handle);
}

EFI_STATUS
EFIAPI
RiscVSmbiosInstallCommonTables (
  IN CONST RISCV_SMBIOS_PLATFORM_INFO *Info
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
  CONST CHAR8          *Type0Strings[4];
  CONST CHAR8          *Type1Strings[7];
  CONST CHAR8          *Type2Strings[7];
  CONST CHAR8          *Type3Strings[5];
  CONST CHAR8          *Type4Strings[8];
  CONST CHAR8          *Type13Strings[2];
  CONST CHAR8          *Type17Strings[8];
  CONST CHAR8          *EmptyStrings[1];
  UINT32               HartCount;
  UINT64               DramBase;
  UINT64               DramSize;
  UINT64               DramMb;
  UINT64               DramKb;
  UINT64               LastByte;

  Status = RiscVSmbiosGetProtocol (&Smbios);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Type0Strings[0] = RiscVSmbiosString (Info->BiosVendor);
  Type0Strings[1] = RiscVSmbiosString (Info->BiosVersion);
  Type0Strings[2] = RiscVSmbiosString (Info->BiosReleaseDate);
  Type0Strings[3] = NULL;

  Type1Strings[0] = RiscVSmbiosString (Info->SystemManufacturer);
  Type1Strings[1] = RiscVSmbiosString (Info->SystemProductName);
  Type1Strings[2] = RiscVSmbiosString (Info->SystemVersion);
  Type1Strings[3] = RiscVSmbiosString (Info->SystemSerialNumber);
  Type1Strings[4] = RiscVSmbiosString (Info->SystemSkuNumber);
  Type1Strings[5] = RiscVSmbiosString (Info->SystemFamily);
  Type1Strings[6] = NULL;

  Type2Strings[0] = RiscVSmbiosString (Info->BoardManufacturer);
  Type2Strings[1] = RiscVSmbiosString (Info->BoardProductName);
  Type2Strings[2] = RiscVSmbiosString (Info->BoardVersion);
  Type2Strings[3] = RiscVSmbiosString (Info->BoardSerialNumber);
  Type2Strings[4] = RiscVSmbiosString (Info->BoardAssetTag);
  Type2Strings[5] = RiscVSmbiosString (Info->BoardLocationInChassis);
  Type2Strings[6] = NULL;

  Type3Strings[0] = RiscVSmbiosString (Info->ChassisManufacturer);
  Type3Strings[1] = RiscVSmbiosString (Info->ChassisVersion);
  Type3Strings[2] = RiscVSmbiosString (Info->ChassisSerialNumber);
  Type3Strings[3] = RiscVSmbiosString (Info->ChassisAssetTag);
  Type3Strings[4] = NULL;

  Type4Strings[0] = RiscVSmbiosString (Info->ProcessorSocket);
  Type4Strings[1] = RiscVSmbiosString (Info->ProcessorManufacturer);
  Type4Strings[2] = RiscVSmbiosString (Info->ProcessorVersion);
  Type4Strings[3] = RiscVSmbiosString (Info->ProcessorSerialNumber);
  Type4Strings[4] = RiscVSmbiosString (Info->ProcessorAssetTag);
  Type4Strings[5] = RiscVSmbiosString (Info->ProcessorPartNumber);
  Type4Strings[6] = RiscVSmbiosString (Info->ProcessorSocketType);
  Type4Strings[7] = NULL;

  Type13Strings[0] = (Info->BiosLanguage != NULL) ? Info->BiosLanguage : mDefaultBiosLanguage;
  Type13Strings[1] = NULL;

  Type17Strings[0] = RiscVSmbiosString (Info->MemoryDeviceLocator);
  Type17Strings[1] = RiscVSmbiosString (Info->MemoryBankLocator);
  Type17Strings[2] = RiscVSmbiosString (Info->MemoryManufacturer);
  Type17Strings[3] = RiscVSmbiosString (Info->MemorySerialNumber);
  Type17Strings[4] = RiscVSmbiosString (Info->MemoryAssetTag);
  Type17Strings[5] = RiscVSmbiosString (Info->MemoryPartNumber);
  Type17Strings[6] = RiscVSmbiosString (Info->MemoryFirmwareVersion);
  Type17Strings[7] = NULL;

  EmptyStrings[0] = NULL;

  RiscVSmbiosGetDramRange (&DramBase, &DramSize);
  HartCount = RiscVSmbiosGetHartCount ();
  DramMb    = DramSize / SIZE_1MB;
  DramKb    = DramSize / SIZE_1KB;

  //
  // Type 0: BIOS (firmware ROM) information.
  //
  Status = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mSmbiosType0, Type0Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 13: BIOS language information.
  //
  Status = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mSmbiosType13, Type13Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 1.
  //
  Status = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mSmbiosType1, Type1Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 3 then Type 2, which references the chassis handle.
  //
  Status = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mSmbiosType3, Type3Strings, &ChassisHandle);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  CopyMem (&Type2, &mSmbiosType2, sizeof (Type2));
  Type2.ChassisHandle = ChassisHandle;
  Type2.Hdr.Length    = (UINT8)OFFSET_OF (SMBIOS_TABLE_TYPE2, ContainedObjectHandles);
  Status              = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type2, Type2Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 4: one socket with one core and one thread per hart.
  //
  CopyMem (&Type4, &mSmbiosType4, sizeof (Type4));
  Type4.CoreCount         = (UINT8)MIN (HartCount, 0xFFU);
  Type4.EnabledCoreCount  = Type4.CoreCount;
  Type4.ThreadCount       = Type4.CoreCount;
  Type4.CoreCount2        = (UINT16)MIN (HartCount, 0xFFFFU);
  Type4.EnabledCoreCount2 = Type4.CoreCount2;
  Type4.ThreadCount2      = Type4.CoreCount2;
  Status                  = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type4, Type4Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 16: physical memory array.
  //
  CopyMem (&Type16, &mSmbiosType16, sizeof (Type16));
  if (DramKb > 0xFFFFFFFFULL) {
    Type16.MaximumCapacity         = 0x80000000;
    Type16.ExtendedMaximumCapacity = DramSize;
  } else {
    Type16.MaximumCapacity = (UINT32)DramKb;
  }

  Status = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type16, EmptyStrings, &MemoryArrayHandle);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 17: memory device.
  //
  CopyMem (&Type17, &mSmbiosType17, sizeof (Type17));
  Type17.MemoryArrayHandle = MemoryArrayHandle;
  if (DramMb > 0x7FFFULL) {
    Type17.Size         = 0x7FFF;
    Type17.ExtendedSize = (UINT32)MIN (DramMb, 0xFFFFFFFFULL);
  } else {
    Type17.Size = (UINT16)DramMb;
  }

  Type17.VolatileSize = DramSize;
  Type17.LogicalSize  = DramSize;
  Status              = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type17, Type17Strings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 19: memory array mapped address for the DRAM window.
  //
  CopyMem (&Type19, &mSmbiosType19, sizeof (Type19));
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
  Status                         = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&Type19, EmptyStrings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Type 32: boot status.
  //
  Status = RiscVSmbiosAddRecordInternal (Smbios, (EFI_SMBIOS_TABLE_HEADER *)&mSmbiosType32, EmptyStrings, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return EFI_SUCCESS;
}
