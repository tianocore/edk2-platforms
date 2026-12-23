/** @file
  ACPI platform driver for the BOSC Xiangshan Kunminghu platform.

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "AcpiPlatformDxe.h"

#include <IndustryStandard/SerialPortConsoleRedirectionTable.h>

//
// SPCR Rev 4 ends with a zero-length NameSpaceString[] array; wrap it in a
// structure that carries the two bytes of the root-scope path ".\0".
//
#pragma pack(1)
typedef struct {
  EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_4    Spcr;
  CHAR8                                               NameSpaceString[2];
} KMH_SPCR_TABLE;
#pragma pack()

/**
  Compute and store the ACPI table checksum.
**/
STATIC
VOID
KmhAcpiChecksum (
  IN OUT UINT8  *Buffer,
  IN     UINTN  Size
  )
{
  UINTN  Offset;

  Offset                = OFFSET_OF (EFI_ACPI_DESCRIPTION_HEADER, Checksum);
  Buffer[Offset]        = 0;
  Buffer[Offset]        = CalculateCheckSum8 (Buffer, Size);
}

/**
  Install one ACPI table. The ACPI table protocol makes its own copy, so the
  caller's buffer can be a stack buffer that is released afterwards.
**/
STATIC
EFI_STATUS
KmhInstallTable (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN OUT VOID                 *Table,
  IN UINTN                    TableSize
  )
{
  EFI_STATUS  Status;
  UINTN       TableKey;

  ((EFI_ACPI_DESCRIPTION_HEADER *)Table)->Length = (UINT32)TableSize;
  KmhAcpiChecksum ((UINT8 *)Table, TableSize);

  Status = AcpiTable->InstallAcpiTable (
                        AcpiTable,
                        (EFI_ACPI_COMMON_HEADER *)Table,
                        TableSize,
                        &TableKey
                        );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: InstallAcpiTable failed: %r\n", __func__, Status));
  }

  return Status;
}

/**
  Return the number of bits needed to represent 0 .. Count-1.
**/
UINT8
EFIAPI
KmhImsicNumBits (
  IN UINT32  Count
  )
{
  UINT8  Bits;

  if (Count <= 1) {
    return 0;
  }

  Bits = 0;
  Count--;
  while (Count > 0) {
    Bits++;
    Count >>= 1;
  }

  return Bits;
}

/**
  Fill one RINTC structure (ACPI 6.6, 5.2.12.14).
**/
VOID
EFIAPI
KmhGenerateRintc (
  IN  KMH_TOPOLOGY                  *Topo,
  OUT EFI_ACPI_6_6_RINTC_STRUCTURE  *Rintc,
  IN  UINTN                         HartIdx
  )
{
  UINT64  ImsicSize;

  //
  // Each hart has 1 + 2^GuestIndexBits 4KB pages in the S-mode IMSIC.
  //
  ImsicSize = (1 + (1ULL << Topo->ImsicGuestIndexBits)) * KMH_IMSIC_HART_PAGE;

  Rintc->Type      = EFI_ACPI_6_6_RINTC;
  Rintc->Length    = sizeof (EFI_ACPI_6_6_RINTC_STRUCTURE);
  Rintc->Version   = EFI_ACPI_6_6_RINTC_STRUCTURE_VERSION;
  Rintc->Reserved  = 0;
  Rintc->Flags     = EFI_ACPI_6_6_RINTC_FLAG_ENABLE;
  Rintc->HartId    = Topo->HartIds[HartIdx];
  Rintc->Uid       = (UINT32)Topo->HartIds[HartIdx];
  Rintc->ExtIntcId = 0;
  Rintc->ImsicAddr = Topo->ImsicBase
                     + ((UINT64)Topo->SocketId[HartIdx] << Topo->ImsicGroupIndexShift)
                     + (UINT64)Topo->LocalCpuId[HartIdx] * ImsicSize;
  Rintc->ImsicSize = (UINT32)ImsicSize;
}

/**
  Install the FADT (hardware-reduced profile).
**/
EFI_STATUS
EFIAPI
KmhInstallFadt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  )
{
  EFI_ACPI_6_6_FIXED_ACPI_DESCRIPTION_TABLE  Fadt;

  ZeroMem (&Fadt, sizeof (Fadt));

  Fadt.Header.Signature      = EFI_ACPI_6_6_FIXED_ACPI_DESCRIPTION_TABLE_SIGNATURE;
  Fadt.Header.Length         = sizeof (Fadt);
  Fadt.Header.Revision       = EFI_ACPI_6_6_FIXED_ACPI_DESCRIPTION_TABLE_REVISION;
  Fadt.Header.OemRevision    = 0x00000001;
  Fadt.Header.CreatorRevision = ACPI_CREATOR_REVISION;
  Fadt.MinorVersion          = EFI_ACPI_6_6_FIXED_ACPI_DESCRIPTION_TABLE_MINOR_REVISION;
  Fadt.Flags                 = EFI_ACPI_6_6_HW_REDUCED_ACPI;
  Fadt.PreferredPmProfile    = EFI_ACPI_6_6_PM_PROFILE_ENTERPRISE_SERVER;
  Fadt.IaPcBootArch          = 0;

  CopyMem (Fadt.Header.OemId, ACPI_OEM_ID, sizeof (Fadt.Header.OemId));
  Fadt.Header.OemTableId = ACPI_OEM_TABLE_ID_U64;
  Fadt.Header.CreatorId  = ACPI_CREATOR_ID_U32;

  //
  // FADT always describes CPU power management through the MADT/RHCT on
  // RISC-V; no legacy PM blocks are present.
  //
  (VOID)Topo;

  return KmhInstallTable (AcpiTable, &Fadt, sizeof (Fadt));
}

/**
  Install the MADT with RINTC, IMSIC and APLIC structures.
**/
EFI_STATUS
EFIAPI
KmhInstallMadt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  )
{
  EFI_STATUS                                      Status;
  UINTN                                           TableSize;
  UINT8                                           *Buffer;
  UINT8                                           *Ptr;
  UINTN                                           HartIdx;
  UINT16                                          MaxHartsPerSocket;
  UINT32                                          SocketIdx;
  EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_HEADER  *Madt;
  EFI_ACPI_6_6_IMSIC_STRUCTURE                    *Imsic;
  EFI_ACPI_6_6_APLIC_STRUCTURE                    *Aplic;

  MaxHartsPerSocket = 0;
  for (SocketIdx = 0; SocketIdx < Topo->NumSockets; SocketIdx++) {
    if (Topo->HartsPerSocket[SocketIdx] > MaxHartsPerSocket) {
      MaxHartsPerSocket = (UINT16)Topo->HartsPerSocket[SocketIdx];
    }
  }

  TableSize = sizeof (EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_HEADER)
              + Topo->NumHarts * sizeof (EFI_ACPI_6_6_RINTC_STRUCTURE)
              + sizeof (EFI_ACPI_6_6_IMSIC_STRUCTURE)
              + Topo->NumSockets * sizeof (EFI_ACPI_6_6_APLIC_STRUCTURE);

  Buffer = AllocateZeroPool (TableSize);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Ptr  = Buffer;
  Madt = (EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_HEADER *)Ptr;
  Madt->Header.Signature      = EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_SIGNATURE;
  Madt->Header.Revision       = EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_REVISION;
  Madt->Header.OemRevision    = 0x00000001;
  Madt->Header.CreatorRevision = ACPI_CREATOR_REVISION;
  Madt->LocalApicAddress      = 0;
  Madt->Flags                 = 0;
  CopyMem (Madt->Header.OemId, ACPI_OEM_ID, sizeof (Madt->Header.OemId));
  Madt->Header.OemTableId = ACPI_OEM_TABLE_ID_U64;
  Madt->Header.CreatorId  = ACPI_CREATOR_ID_U32;
  Ptr += sizeof (EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_HEADER);

  for (HartIdx = 0; HartIdx < Topo->NumHarts; HartIdx++) {
    KmhGenerateRintc (Topo, (EFI_ACPI_6_6_RINTC_STRUCTURE *)Ptr, HartIdx);
    Ptr += sizeof (EFI_ACPI_6_6_RINTC_STRUCTURE);
  }

  //
  // One IMSIC structure describing the whole S-mode IMSIC.
  //
  Imsic                  = (EFI_ACPI_6_6_IMSIC_STRUCTURE *)Ptr;
  Imsic->Type            = EFI_ACPI_6_6_IMSIC;
  Imsic->Length          = sizeof (EFI_ACPI_6_6_IMSIC_STRUCTURE);
  Imsic->Version         = EFI_ACPI_6_6_IMSIC_STRUCTURE_VERSION;
  Imsic->Flags           = 0;
  Imsic->NumIds          = (UINT16)Topo->ImsicNumIds;
  Imsic->NumGuestIds     = (UINT16)Topo->ImsicNumIds;
  Imsic->GuestIndexBits  = (UINT8)Topo->ImsicGuestIndexBits;
  Imsic->HartIndexBits   = KmhImsicNumBits (MaxHartsPerSocket);
  Imsic->GroupIndexBits  = KmhImsicNumBits (Topo->NumSockets);
  Imsic->GroupIndexShift = (UINT8)Topo->ImsicGroupIndexShift;
  Ptr                   += sizeof (EFI_ACPI_6_6_IMSIC_STRUCTURE);

  //
  // One APLIC structure. Because the APLIC is in MSI mode (msi-parent points
  // at the IMSIC), NumIdcs is zero and interrupts are delivered as MSIs.
  //
  for (SocketIdx = 0; SocketIdx < Topo->NumSockets; SocketIdx++) {
    Aplic            = (EFI_ACPI_6_6_APLIC_STRUCTURE *)Ptr;
    Aplic->Type      = EFI_ACPI_6_6_APLIC;
    Aplic->Length    = sizeof (EFI_ACPI_6_6_APLIC_STRUCTURE);
    Aplic->Version   = EFI_ACPI_6_6_APLIC_STRUCTURE_VERSION;
    Aplic->Id        = (UINT8)SocketIdx;
    Aplic->Flags     = 0;
    Aplic->NumIdcs   = 0;
    Aplic->NumSources = (UINT16)Topo->AplicNumSources;
    Aplic->GsiBase   = (UINT32)(Topo->AplicNumSources * SocketIdx);
    Aplic->BaseAddr  = Topo->AplicBase + Topo->AplicSize * SocketIdx;
    Aplic->Size      = (UINT32)Topo->AplicSize;
    Ptr             += sizeof (EFI_ACPI_6_6_APLIC_STRUCTURE);
  }

  Status = KmhInstallTable (AcpiTable, Buffer, TableSize);
  FreePool (Buffer);
  return Status;
}

/**
  Install the RHCT (ISA string, CMO, MMU and per-hart info nodes).
**/
EFI_STATUS
EFIAPI
KmhInstallRhct (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  )
{
  EFI_STATUS                                  Status;
  UINTN                                       TableSize;
  UINT8                                       *Buffer;
  UINT8                                       *Ptr;
  UINTN                                       HartIdx;
  UINT32                                      IsaOffset;
  UINT32                                      CmoOffset;
  UINT32                                      MmuOffset;
  UINTN                                       IsaLen;
  UINTN                                       IsaAlignedLen;
  UINT16                                      NumOffsets;
  UINT32                                      NumNodes;
  EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE  *Rhct;
  EFI_ACPI_6_6_RHCT_ISA_STRING_NODE           *IsaNode;
  EFI_ACPI_6_6_RHCT_MMU_NODE                  *MmuNode;
  EFI_ACPI_6_6_RHCT_HART_INFO_NODE            *HartNode;
  UINT32                                      *OffsetPtr;

  if (Topo->IsaString[0] == '\0') {
    AsciiStrCpyS (Topo->IsaString, sizeof (Topo->IsaString), "rv64imafdc");
  }

  IsaLen        = AsciiStrLen (Topo->IsaString) + 1;
  IsaAlignedLen = (IsaLen % 2) ? (IsaLen + 1) : IsaLen;

  NumNodes = 2 + Topo->NumHarts;                    // ISA + MMU + harts
  if (Topo->HasZicbom || Topo->HasZicboz) {
    NumNodes++;
  }

  NumOffsets = 2;                                   // ISA + MMU
  if (Topo->HasZicbom || Topo->HasZicboz) {
    NumOffsets++;
  }

  TableSize = sizeof (EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE)
              + sizeof (EFI_ACPI_6_6_RHCT_ISA_STRING_NODE) + IsaAlignedLen
              + sizeof (EFI_ACPI_6_6_RHCT_MMU_NODE)
              + Topo->NumHarts
              * (sizeof (EFI_ACPI_6_6_RHCT_HART_INFO_NODE) + NumOffsets * sizeof (UINT32));
  if (Topo->HasZicbom || Topo->HasZicboz) {
    TableSize += sizeof (EFI_ACPI_6_6_RHCT_CMO_NODE);
  }

  Buffer = AllocateZeroPool (TableSize);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Ptr  = Buffer;
  Rhct = (EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE *)Ptr;
  Rhct->Header.Signature      = EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE_SIGNATURE;
  Rhct->Header.Revision       = EFI_ACPI_6_6_RHCT_TABLE_REVISION;
  Rhct->Header.OemRevision    = 0x00000001;
  Rhct->Header.CreatorRevision = ACPI_CREATOR_REVISION;
  Rhct->Flags                 = 0;
  Rhct->TimeBaseFreq          = Topo->TimebaseFrequency;
  Rhct->NodeCount             = NumNodes;
  Rhct->NodeOffset            = sizeof (EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE);
  CopyMem (Rhct->Header.OemId, ACPI_OEM_ID, sizeof (Rhct->Header.OemId));
  Rhct->Header.OemTableId = ACPI_OEM_TABLE_ID_U64;
  Rhct->Header.CreatorId  = ACPI_CREATOR_ID_U32;
  Ptr += sizeof (EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE);

  IsaOffset         = (UINT32)(Ptr - Buffer);
  IsaNode           = (EFI_ACPI_6_6_RHCT_ISA_STRING_NODE *)Ptr;
  IsaNode->Node.Type      = EFI_ACPI_6_6_RHCT_NODE_TYPE_ISA_STRING;
  IsaNode->Node.Length    = (UINT16)(sizeof (EFI_ACPI_6_6_RHCT_ISA_STRING_NODE) + IsaAlignedLen);
  IsaNode->Node.Revision  = EFI_ACPI_6_6_RHCT_ISA_NODE_STRUCTURE_VERSION;
  IsaNode->IsaLength      = (UINT16)IsaLen;
  CopyMem (IsaNode->Isa, Topo->IsaString, IsaLen);
  Ptr += IsaNode->Node.Length;

  CmoOffset = 0;
  if (Topo->HasZicbom || Topo->HasZicboz) {
    EFI_ACPI_6_6_RHCT_CMO_NODE  *CmoNode = (EFI_ACPI_6_6_RHCT_CMO_NODE *)Ptr;

    CmoOffset            = (UINT32)(Ptr - Buffer);
    CmoNode->Node.Type   = EFI_ACPI_6_6_RHCT_NODE_TYPE_CMO;
    CmoNode->Node.Length = (UINT16)sizeof (EFI_ACPI_6_6_RHCT_CMO_NODE);
    CmoNode->Node.Revision = EFI_ACPI_6_6_RHCT_CMO_NODE_STRUCTURE_VERSION;
    CmoNode->CbomBlockSize = Topo->HasZicbom ? (UINT8)Topo->CbomBlockSize : 0;
    CmoNode->CbopBlockSize = 0;
    CmoNode->CbozBlockSize = Topo->HasZicboz ? (UINT8)Topo->CbozBlockSize : 0;
    Ptr += CmoNode->Node.Length;
  }

  MmuOffset             = (UINT32)(Ptr - Buffer);
  MmuNode               = (EFI_ACPI_6_6_RHCT_MMU_NODE *)Ptr;
  MmuNode->Node.Type    = EFI_ACPI_6_6_RHCT_NODE_TYPE_MMU;
  MmuNode->Node.Length  = (UINT16)sizeof (EFI_ACPI_6_6_RHCT_MMU_NODE);
  MmuNode->Node.Revision = EFI_ACPI_6_6_RHCT_MMU_NODE_STRUCTURE_VERSION;
  MmuNode->MmuType      = Topo->MmuType;
  Ptr += MmuNode->Node.Length;

  for (HartIdx = 0; HartIdx < Topo->NumHarts; HartIdx++) {
    HartNode               = (EFI_ACPI_6_6_RHCT_HART_INFO_NODE *)Ptr;
    HartNode->Node.Type    = EFI_ACPI_6_6_RHCT_NODE_TYPE_HART_INFO;
    HartNode->Node.Length  = (UINT16)(sizeof (EFI_ACPI_6_6_RHCT_HART_INFO_NODE)
                                      + NumOffsets * sizeof (UINT32));
    HartNode->Node.Revision = EFI_ACPI_6_6_RHCT_HART_INFO_NODE_STRUCTURE_VERSION;
    HartNode->NumOffsets   = NumOffsets;
    HartNode->Uid          = (UINT32)Topo->HartIds[HartIdx];

    OffsetPtr = HartNode->Offsets;
    *OffsetPtr++ = IsaOffset;
    if (CmoOffset != 0) {
      *OffsetPtr++ = CmoOffset;
    }

    *OffsetPtr = MmuOffset;
    Ptr       += HartNode->Node.Length;
  }

  Status = KmhInstallTable (AcpiTable, Buffer, TableSize);
  FreePool (Buffer);
  return Status;
}

/**
  Install the SPCR for the ns16550a UART.
**/
EFI_STATUS
EFIAPI
KmhInstallSpcr (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  )
{
  KMH_SPCR_TABLE  Table;

  ZeroMem (&Table, sizeof (Table));

  Table.Spcr.Header.Signature      = SIGNATURE_32 ('S', 'P', 'C', 'R');
  Table.Spcr.Header.Length         = sizeof (Table);
  Table.Spcr.Header.Revision       = EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_REVISION_4;
  Table.Spcr.Header.OemRevision    = 0x00000001;
  Table.Spcr.Header.CreatorRevision = ACPI_CREATOR_REVISION;
  CopyMem (Table.Spcr.Header.OemId, ACPI_OEM_ID, sizeof (Table.Spcr.Header.OemId));
  Table.Spcr.Header.OemTableId = ACPI_OEM_TABLE_ID_U64;
  Table.Spcr.Header.CreatorId  = ACPI_CREATOR_ID_U32;

  Table.Spcr.InterfaceType = EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_INTERFACE_TYPE_16550_WITH_GAS;

  Table.Spcr.BaseAddress.AddressSpaceId    = EFI_ACPI_6_6_SYSTEM_MEMORY;
  Table.Spcr.BaseAddress.RegisterBitWidth  = 8;
  Table.Spcr.BaseAddress.RegisterBitOffset = 0;
  Table.Spcr.BaseAddress.AccessSize        = EFI_ACPI_6_6_BYTE;
  Table.Spcr.BaseAddress.Address           = Topo->UartBase;

  //
  // Bit 4 marks a RISC-V PLIC/APLIC interrupt in SPCR revision 4.
  //
  Table.Spcr.InterruptType         = BIT4;
  Table.Spcr.GlobalSystemInterrupt = Topo->UartGsi;
  Table.Spcr.BaudRate              = EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_BAUD_RATE_115200;
  Table.Spcr.Parity                = EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_PARITY_NO_PARITY;
  Table.Spcr.StopBits              = EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_STOP_BITS_1;
  Table.Spcr.FlowControl           = 0;
  Table.Spcr.TerminalType          = EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_TERMINAL_TYPE_ANSI;
  Table.Spcr.PciDeviceId           = 0xFFFF;
  Table.Spcr.PciVendorId           = 0xFFFF;
  Table.Spcr.UartClockFrequency    = (UINT32)KMH_UART_CLOCK_HZ;
  Table.Spcr.PreciseBaudRate       = 115200;

  Table.Spcr.NameSpaceStrLength = 2;
  Table.Spcr.NameSpaceStrOffset = (UINT16)OFFSET_OF (KMH_SPCR_TABLE, NameSpaceString);
  Table.NameSpaceString[0]      = '.';
  Table.NameSpaceString[1]      = '\0';

  return KmhInstallTable (AcpiTable, &Table, sizeof (Table));
}

/**
  Install the SRAT (RINTC affinity per hart plus the DRAM range).
**/
EFI_STATUS
EFIAPI
KmhInstallSrat (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  )
{
  EFI_STATUS                                  Status;
  UINTN                                       TableSize;
  UINT8                                       *Buffer;
  UINT8                                       *Ptr;
  UINTN                                       HartIdx;
  EFI_ACPI_6_6_SYSTEM_RESOURCE_AFFINITY_TABLE_HEADER  *Srat;
  EFI_ACPI_6_6_RINTC_AFFINITY_STRUCTURE       *RintcAffinity;
  EFI_ACPI_6_6_MEMORY_AFFINITY_STRUCTURE      *MemAffinity;

  TableSize = sizeof (EFI_ACPI_6_6_SYSTEM_RESOURCE_AFFINITY_TABLE_HEADER)
              + Topo->NumHarts * sizeof (EFI_ACPI_6_6_RINTC_AFFINITY_STRUCTURE);
  if (Topo->DramSize != 0) {
    TableSize += sizeof (EFI_ACPI_6_6_MEMORY_AFFINITY_STRUCTURE);
  }

  Buffer = AllocateZeroPool (TableSize);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Ptr  = Buffer;
  Srat = (EFI_ACPI_6_6_SYSTEM_RESOURCE_AFFINITY_TABLE_HEADER *)Ptr;
  Srat->Header.Signature      = SIGNATURE_32 ('S', 'R', 'A', 'T');
  Srat->Header.Revision       = EFI_ACPI_6_6_SYSTEM_RESOURCE_AFFINITY_TABLE_REVISION;
  Srat->Header.OemRevision    = 0x00000001;
  Srat->Header.CreatorRevision = ACPI_CREATOR_REVISION;
  Srat->Reserved1             = 1;
  CopyMem (Srat->Header.OemId, ACPI_OEM_ID, sizeof (Srat->Header.OemId));
  Srat->Header.OemTableId = ACPI_OEM_TABLE_ID_U64;
  Srat->Header.CreatorId  = ACPI_CREATOR_ID_U32;
  Ptr += sizeof (EFI_ACPI_6_6_SYSTEM_RESOURCE_AFFINITY_TABLE_HEADER);

  for (HartIdx = 0; HartIdx < Topo->NumHarts; HartIdx++) {
    RintcAffinity                  = (EFI_ACPI_6_6_RINTC_AFFINITY_STRUCTURE *)Ptr;
    RintcAffinity->Type            = EFI_ACPI_6_6_RINTC_AFFINITY;
    RintcAffinity->Length          = sizeof (EFI_ACPI_6_6_RINTC_AFFINITY_STRUCTURE);
    RintcAffinity->ProximityDomain = Topo->SocketId[HartIdx];
    RintcAffinity->AcpiProcessorUid = (UINT32)Topo->HartIds[HartIdx];
    RintcAffinity->Flags           = EFI_ACPI_6_6_RINTC_AFFINITY_STRUCTURE_ENABLED;
    RintcAffinity->ClockDomain     = 0;
    Ptr += sizeof (EFI_ACPI_6_6_RINTC_AFFINITY_STRUCTURE);
  }

  if (Topo->DramSize != 0) {
    MemAffinity                  = (EFI_ACPI_6_6_MEMORY_AFFINITY_STRUCTURE *)Ptr;
    MemAffinity->Type            = EFI_ACPI_6_6_MEMORY_AFFINITY;
    MemAffinity->Length          = sizeof (EFI_ACPI_6_6_MEMORY_AFFINITY_STRUCTURE);
    MemAffinity->ProximityDomain = 0;
    MemAffinity->AddressBaseLow  = (UINT32)Topo->DramBase;
    MemAffinity->AddressBaseHigh = (UINT32)(Topo->DramBase >> 32);
    MemAffinity->LengthLow       = (UINT32)Topo->DramSize;
    MemAffinity->LengthHigh      = (UINT32)(Topo->DramSize >> 32);
    MemAffinity->Flags           = EFI_ACPI_6_6_MEMORY_ENABLED;
    Ptr += sizeof (EFI_ACPI_6_6_MEMORY_AFFINITY_STRUCTURE);
  }

  Status = KmhInstallTable (AcpiTable, Buffer, TableSize);
  FreePool (Buffer);
  return Status;
}

/**
  Driver entry point.
**/
EFI_STATUS
EFIAPI
AcpiPlatformDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS               Status;
  EFI_ACPI_TABLE_PROTOCOL  *AcpiTable;
  KMH_TOPOLOGY             Topo;

  Status = gBS->LocateProtocol (&gEfiAcpiTableProtocolGuid, NULL, (VOID **)&AcpiTable);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: EFI_ACPI_TABLE_PROTOCOL not found: %r\n", __func__, Status));
    return Status;
  }

  Status = KmhDiscoverTopology (&Topo);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: topology discovery failed: %r\n", __func__, Status));
    return Status;
  }

  //
  // FADT is installed first so that the ACPI table manager can link it with
  // the DSDT when the latter is installed.
  //
  Status = KmhInstallFadt (AcpiTable, &Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = KmhInstallMadt (AcpiTable, &Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = KmhInstallRhct (AcpiTable, &Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = KmhInstallSpcr (AcpiTable, &Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = KmhInstallSrat (AcpiTable, &Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = KmhInstallDsdt (AcpiTable, &Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  DEBUG ((DEBUG_INFO, "%a: all ACPI tables installed\n", __func__));
  return EFI_SUCCESS;
}