/** @file
  DSDT generation for the BOSC Xiangshan Kunminghu platform.

  Describes CPUs (ACPI0007), the S-mode APLIC (RSCV0002), the ns16550a UART
  (RSCV0003), the virtio-mmio transports (LNRO0005) and the boot ROM window
  (PNP0C02). DRAM is described by the SRAT memory affinity structure and the
  UEFI memory map, which is the standard ACPI representation for system RAM.

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "AcpiPlatformDxe.h"

#include <Library/AmlLib/AmlLib.h>

//
// "Device Properties" _DSD UUID, used to expose the UART input clock
// (clock-frequency) to the 8250 driver.
//
STATIC CONST EFI_GUID  mUartClockDsdUuid = {
  0xDAFFD814, 0x6EBA, 0x4D8C, { 0x8A, 0x91, 0xBC, 0x9B, 0xBF, 0x4A, 0xA3, 0x01 }
};

/**
  Add a _CRS resource template with one 32-bit fixed memory range and,
  optionally, one level-triggered active-high interrupt.
**/
STATIC
EFI_STATUS
AddCrsMem32Irq (
  IN AML_OBJECT_NODE_HANDLE  DevNode,
  IN UINT32                  Base,
  IN UINT32                  Size,
  IN UINT32                  Gsi,
  IN BOOLEAN                 HasIrq
  )
{
  EFI_STATUS              Status;
  AML_OBJECT_NODE_HANDLE  CrsNode;

  Status = AmlCodeGenNameResourceTemplate ("_CRS", DevNode, &CrsNode);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: _CRS template failed: %r\n", __func__, Status));
    return Status;
  }

  Status = AmlCodeGenRdMemory32Fixed (TRUE, Base, Size, CrsNode, NULL);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: Memory32Fixed failed: %r\n", __func__, Status));
    return Status;
  }

  if (HasIrq) {
    Status = AmlCodeGenRdInterrupt (
               TRUE,     // ResourceConsumer
               FALSE,    // Level triggered
               FALSE,    // Active high
               FALSE,    // Exclusive
               &Gsi,
               1,
               CrsNode,
               NULL
               );
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "%a: Interrupt failed: %r\n", __func__, Status));
      return Status;
    }
  }

  return EFI_SUCCESS;
}

/**
  Add one CPU device (ACPI0007) with its RINTC _MAT buffer.
**/
STATIC
EFI_STATUS
AddCpuDevices (
  IN KMH_TOPOLOGY           *Topo,
  IN AML_OBJECT_NODE_HANDLE SbNode
  )
{
  EFI_STATUS                    Status;
  UINTN                         HartIdx;
  CHAR8                         DevName[5];
  AML_OBJECT_NODE_HANDLE        CpuNode;
  EFI_ACPI_6_6_RINTC_STRUCTURE  Rintc;

  for (HartIdx = 0; HartIdx < Topo->NumHarts; HartIdx++) {
    AsciiSPrint (DevName, sizeof (DevName), "C%03X", (UINT32)HartIdx);

    Status = AmlCodeGenDevice (DevName, SbNode, &CpuNode);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "%a: %a device failed: %r\n", __func__, DevName, Status));
      return Status;
    }

    Status = AmlCodeGenNameString ("_HID", "ACPI0007", CpuNode, NULL);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = AmlCodeGenNameInteger ("_UID", Topo->HartIds[HartIdx], CpuNode, NULL);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    KmhGenerateRintc (Topo, &Rintc, HartIdx);

    //
    // _MAT returns the same RINTC entry that appears in the MADT.
    //
    Status = AmlCodeGenMethodRetBuffer (
               "_MAT",
               (UINT8 *)&Rintc,
               sizeof (Rintc),
               0,
               FALSE,
               0,
               CpuNode,
               NULL
               );
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "%a: _MAT failed: %r\n", __func__, Status));
      return Status;
    }
  }

  return EFI_SUCCESS;
}

/**
  Add the S-mode APLIC device (RSCV0002).
**/
STATIC
EFI_STATUS
AddAplicDevice (
  IN KMH_TOPOLOGY           *Topo,
  IN AML_OBJECT_NODE_HANDLE SbNode
  )
{
  EFI_STATUS              Status;
  AML_OBJECT_NODE_HANDLE  IcNode;

  Status = AmlCodeGenDevice ("IC00", SbNode, &IcNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameString ("_HID", "RSCV0002", IcNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameInteger ("_UID", 0, IcNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Global System Interrupt base of this APLIC.
  //
  Status = AmlCodeGenNameInteger ("_GSB", 0, IcNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return AddCrsMem32Irq (
           IcNode,
           (UINT32)Topo->AplicBase,
           (UINT32)Topo->AplicSize,
           0,
           FALSE
           );
}

/**
  Add the console UART (RSCV0003), including the input clock in _DSD.
**/
STATIC
EFI_STATUS
AddUartDevice (
  IN KMH_TOPOLOGY           *Topo,
  IN AML_OBJECT_NODE_HANDLE SbNode
  )
{
  EFI_STATUS              Status;
  AML_OBJECT_NODE_HANDLE  UartNode;
  AML_OBJECT_NODE_HANDLE  DsdNode;
  AML_OBJECT_NODE_HANDLE  PropPkgNode;

  Status = AmlCodeGenDevice ("COM0", SbNode, &UartNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameString ("_HID", "RSCV0003", UartNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameInteger ("_UID", 0, UartNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // 当前的 OpenSBI 未使能 AIA，APLIC/IMSIC 无法注册 IRQ domain，
  // 因此 UART 不声明中断，由 8250 驱动退化为轮询模式工作。
  //
  Status = AddCrsMem32Irq (
             UartNode,
             (UINT32)Topo->UartBase,
             (UINT32)Topo->UartSize,
             Topo->UartGsi,
             FALSE
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Name (_DSD, Package () {
  //   ToUUID("daffd814-6eba-4d8c-8a91-bc9bbf4aa301"),
  //   Package () {
  //     Package () { "clock-frequency", 50000000 },
  //     Package () { "reg-shift", 2 },
  //     Package () { "reg-io-width", 4 },
  //   }
  // })
  //
  Status = AmlCodeGenNamePackage ("_DSD", UartNode, &DsdNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlAddDeviceDataDescriptorPackage (&mUartClockDsdUuid, DsdNode, &PropPkgNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlAddNameIntegerPackage ("clock-frequency", KMH_UART_CLOCK_HZ, PropPkgNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlAddNameIntegerPackage ("reg-shift", 2, PropPkgNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return AmlAddNameIntegerPackage ("reg-io-width", 4, PropPkgNode);
}

/**
  Add one device per virtio-mmio transport (LNRO0005).
**/
STATIC
EFI_STATUS
AddVirtioDevices (
  IN KMH_TOPOLOGY           *Topo,
  IN AML_OBJECT_NODE_HANDLE SbNode
  )
{
  EFI_STATUS              Status;
  UINTN                   Index;
  CHAR8                   DevName[5];
  AML_OBJECT_NODE_HANDLE  VirtioNode;

  for (Index = 0; Index < Topo->NumVirtio; Index++) {
    AsciiSPrint (DevName, sizeof (DevName), "VR%02X", (UINT32)Index);

    Status = AmlCodeGenDevice (DevName, SbNode, &VirtioNode);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = AmlCodeGenNameString ("_HID", "LNRO0005", VirtioNode, NULL);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = AmlCodeGenNameInteger ("_UID", Index, VirtioNode, NULL);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    //
    // The transports are cache coherent (the platform has no non-coherent
    // DMA windows).
    //
    Status = AmlCodeGenNameInteger ("_CCA", 1, VirtioNode, NULL);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = AddCrsMem32Irq (
               VirtioNode,
               (UINT32)Topo->Virtio[Index].Base,
               (UINT32)Topo->Virtio[Index].Size,
               Topo->Virtio[Index].Gsi,
               TRUE
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  return EFI_SUCCESS;
}

/**
  Describe the boot ROM window as a reserved motherboard resource so that the
  OS does not hand it out to device drivers.
**/
STATIC
EFI_STATUS
AddRomDevice (
  IN KMH_TOPOLOGY           *Topo,
  IN AML_OBJECT_NODE_HANDLE SbNode
  )
{
  EFI_STATUS              Status;
  AML_OBJECT_NODE_HANDLE  RomNode;

  Status = AmlCodeGenDevice ("FW00", SbNode, &RomNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameString ("_HID", "PNP0C02", RomNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameInteger ("_UID", 0, RomNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return AddCrsMem32Irq (
           RomNode,
           (UINT32)Topo->RomBase,
           (UINT32)Topo->RomSize,
           0,
           FALSE
           );
}

/**
  Build, checksum and install the DSDT.
**/
EFI_STATUS
EFIAPI
KmhInstallDsdt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN KMH_TOPOLOGY             *Topo
  )
{
  EFI_STATUS                   Status;
  UINTN                        TableKey;
  AML_ROOT_NODE_HANDLE         RootNode;
  AML_OBJECT_NODE_HANDLE       SbNode;
  EFI_ACPI_DESCRIPTION_HEADER  *Table;
  UINTN                        ChecksumOffset;

  RootNode = NULL;
  Table    = NULL;

  Status = AmlCodeGenDefinitionBlock (
             "DSDT",
             ACPI_OEM_ID,
             ACPI_OEM_TABLE_ID,
             0x00000001,
             &RootNode
             );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: AmlCodeGenDefinitionBlock failed: %r\n", __func__, Status));
    return Status;
  }

  Status = AmlCodeGenScope ("\\_SB", RootNode, &SbNode);
  if (EFI_ERROR (Status)) {
    goto Done;
  }

  Status = AddCpuDevices (Topo, SbNode);
  if (EFI_ERROR (Status)) {
    goto Done;
  }

  Status = AddAplicDevice (Topo, SbNode);
  if (EFI_ERROR (Status)) {
    goto Done;
  }

  Status = AddUartDevice (Topo, SbNode);
  if (EFI_ERROR (Status)) {
    goto Done;
  }

  Status = AddVirtioDevices (Topo, SbNode);
  if (EFI_ERROR (Status)) {
    goto Done;
  }

  Status = AddRomDevice (Topo, SbNode);
  if (EFI_ERROR (Status)) {
    goto Done;
  }

  Status = AmlSerializeDefinitionBlock (RootNode, &Table);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: AmlSerializeDefinitionBlock failed: %r\n", __func__, Status));
    goto Done;
  }

  ChecksumOffset           = OFFSET_OF (EFI_ACPI_DESCRIPTION_HEADER, Checksum);
  ((UINT8 *)Table)[ChecksumOffset] = 0;
  ((UINT8 *)Table)[ChecksumOffset] = CalculateCheckSum8 ((UINT8 *)Table, Table->Length);

  Status = AcpiTable->InstallAcpiTable (
                        AcpiTable,
                        (EFI_ACPI_COMMON_HEADER *)Table,
                        Table->Length,
                        &TableKey
                        );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: InstallAcpiTable(DSDT) failed: %r\n", __func__, Status));
  }

Done:
  if (Table != NULL) {
    FreePool (Table);
  }

  if (RootNode != NULL) {
    AmlDeleteTree (RootNode);
  }

  return Status;
}