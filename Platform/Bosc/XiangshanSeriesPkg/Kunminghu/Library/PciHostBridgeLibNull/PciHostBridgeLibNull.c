/** @file
  Null PCI Host Bridge Library instance for platforms without PCIe.

  The Kunminghu machine models an FPGA prototype without a PCI host bridge.
  The generic RISC-V AcpiPlatformDxe links against PciHostBridgeLib, so this
  instance reports that there are no root bridges, which makes the ACPI driver
  skip the PCI-related tables and DSDT nodes at runtime.

  Copyright (c) 2026, Bosc. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>
#include <Library/PciHostBridgeLib.h>

/**
  Return all the root bridge instances in an array.

  @param Count  Return the count of root bridge instances.

  @return All the root bridge instances in an array.
          The array should be passed into PciHostBridgeFreeRootBridges()
          when it's not used.
**/
PCI_ROOT_BRIDGE *
EFIAPI
PciHostBridgeGetRootBridges (
  UINTN  *Count
  )
{
  *Count = 0;
  return NULL;
}

/**
  Free the root bridge instances array returned from
  PciHostBridgeGetRootBridges().

  @param Bridges The root bridge instances array.
  @param Count   The count of the array.
**/
VOID
EFIAPI
PciHostBridgeFreeRootBridges (
  PCI_ROOT_BRIDGE  *Bridges,
  UINTN            Count
  )
{
  (VOID)Bridges;
  (VOID)Count;
}

/**
  Inform the platform that the resource conflict happens.

  @param HostBridgeHandle Handle of the Host Bridge.
  @param Configuration    Pointer to PCI I/O and PCI memory resource
                          descriptors.
**/
VOID
EFIAPI
PciHostBridgeResourceConflict (
  EFI_HANDLE  HostBridgeHandle,
  VOID        *Configuration
  )
{
  (VOID)HostBridgeHandle;
  (VOID)Configuration;
}
