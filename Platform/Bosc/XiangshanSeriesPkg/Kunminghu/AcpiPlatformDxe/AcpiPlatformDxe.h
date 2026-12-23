/** @file
  ACPI table generation for the BOSC Xiangshan Kunminghu platform.

  Installs the following tables to describe the platform to the OS:

    FADT - Fixed ACPI Description Table (hardware-reduced profile)
    MADT - Multiple APIC Description Table
             RINTC structure  (one per hart)
             IMSIC structure  (S-mode IMSIC)
             APLIC structure  (S-mode APLIC)
    RHCT - RISC-V Hart Capabilities Table
             ISA string node
             CMO node (only when Zicbom/Zicboz are present)
             MMU node
             Hart info node (one per hart)
    SPCR - Serial Port Console Redirection Table (ns16550a UART)
    SRAT - System Resource Affinity Table
             RINTC affinity structure  (one per hart)
             Memory affinity structure (DRAM)
    DSDT - Differentiated System Description Table
             CPU devices      (ACPI0007)
             APLIC device     (RSCV0002)
             UART device      (RSCV0003)
             virtio-mmio      (LNRO0005)
             Boot ROM window  (PNP0C02, reserved)

  CLINT is not represented by a dedicated ACPI object: the time base is
  reported through RHCT and the per-hart timer interrupt through the RINTC
  structure, which is how RISC-V ACPI describes ACLINT/CLINT.

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <PiDxe.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#include <Protocol/AcpiTable.h>
#include <Protocol/FdtClient.h>

#include <IndustryStandard/Acpi66.h>

//
// "xiangshan-kunminghu" machine memory map. Addresses that are not
// described by the device tree (boot ROM, UART interrupt) are taken from
// the board model (hw/riscv/xiangshan_kmh.c).
//
#define KMH_ROM_BASE            0x00001000ULL
#define KMH_ROM_SIZE            0x0000F000ULL
#define KMH_UART_BASE           0x310B0000ULL
#define KMH_UART_SIZE           0x00010000ULL
#define KMH_UART_GSI            10
#define KMH_UART_CLOCK_HZ       50000000ULL
#define KMH_APLIC_S_BASE        0x31120000ULL
#define KMH_APLIC_S_SIZE        0x00008000ULL
#define KMH_APLIC_NUM_SOURCES   96
#define KMH_IMSIC_S_BASE        0x3B000000ULL
#define KMH_IMSIC_S_SIZE        0x00080000ULL
#define KMH_IMSIC_NUM_IDS       255
#define KMH_IMSIC_GUEST_BITS    3
#define KMH_IMSIC_GROUP_SHIFT   24
#define KMH_DRAM_BASE           0x80000000ULL

#define KMH_MAX_HARTS           16
#define KMH_MAX_SOCKETS         1
#define KMH_MAX_VIRTIO          8
#define KMH_VIRTIO_SIZE         0x200ULL
#define KMH_IMSIC_HART_PAGE     0x1000ULL

#define ACPI_OEM_ID             "BOSC  "
#define ACPI_OEM_TABLE_ID       "KUNMINGH"
#define ACPI_OEM_TABLE_ID_U64   SIGNATURE_64 ('K', 'U', 'N', 'M', 'I', 'N', 'G', 'H')
#define ACPI_CREATOR_ID         "UEFI"
#define ACPI_CREATOR_ID_U32     SIGNATURE_32 ('U', 'E', 'F', 'I')
#define ACPI_CREATOR_REVISION   0x00000001

//
// One virtio-mmio transport discovered from the FDT.
//
typedef struct {
  UINT64    Base;
  UINT64    Size;
  UINT32    Gsi;
} KMH_VIRTIO_DEVICE;

//
// Platform topology discovered from the FDT.
//
typedef struct {
  UINT32               NumHarts;
  UINT64               HartIds[KMH_MAX_HARTS];
  UINT32               SocketId[KMH_MAX_HARTS];
  UINT32               LocalCpuId[KMH_MAX_HARTS];
  UINT32               NumSockets;
  UINT32               HartsPerSocket[KMH_MAX_SOCKETS];

  UINT64               TimebaseFrequency;
  CHAR8                IsaString[256];
  BOOLEAN              HasZicbom;
  BOOLEAN              HasZicboz;
  UINT32               CbomBlockSize;   ///< log2 of the CBOM block size
  UINT32               CbozBlockSize;   ///< log2 of the CBOZ block size
  UINT8                MmuType;         ///< 0 = Sv39, 1 = Sv48, 2 = Sv57

  UINT64               ImsicBase;
  UINT64               ImsicSize;
  UINT32               ImsicNumIds;
  UINT32               ImsicGuestIndexBits;
  UINT32               ImsicGroupIndexShift;

  UINT64               AplicBase;
  UINT64               AplicSize;
  UINT32               AplicNumSources;

  UINT64               UartBase;
  UINT64               UartSize;
  UINT32               UartGsi;

  UINT64               RomBase;
  UINT64               RomSize;

  UINT64               DramBase;
  UINT64               DramSize;

  UINT32               NumVirtio;
  KMH_VIRTIO_DEVICE    Virtio[KMH_MAX_VIRTIO];
} KMH_TOPOLOGY;

//
// Topology discovery (Topology.c)
//
EFI_STATUS
EFIAPI
KmhDiscoverTopology (
  OUT KMH_TOPOLOGY  *Topo
  );

//
// ACPI table builders (AcpiPlatformDxe.c)
//
EFI_STATUS
EFIAPI
KmhInstallFadt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  );

EFI_STATUS
EFIAPI
KmhInstallMadt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  );

EFI_STATUS
EFIAPI
KmhInstallRhct (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  );

EFI_STATUS
EFIAPI
KmhInstallSpcr (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  );

EFI_STATUS
EFIAPI
KmhInstallSrat (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  );

EFI_STATUS
EFIAPI
KmhInstallDsdt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  );

//
// Shared helpers (AcpiPlatformDxe.c)
//
UINT8
EFIAPI
KmhImsicNumBits (
  IN UINT32  Count
  );

VOID
EFIAPI
KmhGenerateRintc (
  IN  KMH_TOPOLOGY                    *Topo,
  OUT EFI_ACPI_6_6_RINTC_STRUCTURE    *Rintc,
  IN  UINTN                           HartIdx
  );