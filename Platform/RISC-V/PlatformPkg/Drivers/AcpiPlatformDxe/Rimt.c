/** @file
  RIMT table builder for the RISC-V ACPI driver.

  Layout emitted:
    [0]  EFI_ACPI_6_6_RIMT_STRUCTURE (table header)
    [1]  EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE
    [2]  EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE
         + EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE entries

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "AcpiPlatformDxe.h"

#include <IndustryStandard/RiscVIoMappingTable.h>

#define RIMT_IOMMU_HARDWARE_ID  "RSCV0004"

/**
  Build and install the RISC-V IO Mapping Table (RIMT). This platform
  currently supports one IOMMU and one PCIe root complex.

  This function emits the IOMMU node and the PCIe root complex node, with
  requester ID mappings copied from the PCI host bridge's FDT iommu-map.

  @param[in]  AcpiTable  The ACPI table protocol.
  @param[in]  Topo       Platform topology.

  @retval EFI_SUCCESS           RIMT installed, or no IOMMU present (skipped).
  @retval EFI_OUT_OF_RESOURCES  Buffer allocation failed.
  @retval other                 InstallAcpiTable failed.
**/
EFI_STATUS
EFIAPI
InstallRimt (
  IN EFI_ACPI_TABLE_PROTOCOL  *AcpiTable,
  IN PLATFORM_TOPOLOGY        *Topo
  )
{
  EFI_STATUS                   Status;
  UINTN                        TableKey;
  UINTN                        TableSize;
  UINT8                        *Buffer;
  UINT8                        *Ptr;
  UINT32                       IommuNodeOffset;
  UINTN                        IommuNodeSize;
  UINTN                        PcieNodeSize;
  UINTN                        MappingCount;
  UINTN                        MappingIndex;
  CONST PCIE_IOMMU_ID_MAPPING  *Mappings;

  //
  // Skip if no IOMMU was discovered in the FDT.
  //
  if (Topo->IommuBase == 0) {
    DEBUG ((DEBUG_INFO, "%a: No IOMMU present, skipping RIMT\n", __func__));
    return EFI_SUCCESS;
  }

  if (Topo->PcieEcamBase == 0) {
    DEBUG ((DEBUG_ERROR, "%a: IOMMU present without a supported PCIe root complex\n", __func__));
    return EFI_UNSUPPORTED;
  }

  Mappings     = Topo->PcieIommuMappings;
  MappingCount = Topo->PcieIommuMappingCount;
  if (MappingCount > ((MAX_UINT16 - sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE)) /
                      sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE)))
  {
    return EFI_UNSUPPORTED;
  }

  IommuNodeSize = sizeof (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE);
  PcieNodeSize  = sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE)
                  + MappingCount * sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE);

  //
  // EFI_ACPI_6_6_RIMT_STRUCTURE already includes the standard ACPI header.
  //
  TableSize = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE) + IommuNodeSize + PcieNodeSize;

  Buffer = AllocateZeroPool (TableSize);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Ptr = Buffer;

  //
  // RIMT table header (EFI_ACPI_6_6_RIMT_STRUCTURE).
  //
  {
    EFI_ACPI_6_6_RIMT_STRUCTURE  *Hdr = (EFI_ACPI_6_6_RIMT_STRUCTURE *)Ptr;

    Hdr->Header.Signature = SIGNATURE_32 ('R', 'I', 'M', 'T');
    Hdr->Header.Length    = (UINT32)TableSize;
    Hdr->Header.Revision  = EFI_ACPI_6_6_RIMT_STRUCTURE_VERSION;
    CopyMem ((VOID *)&Hdr->Header.OemId, ACPI_OEM_ID, sizeof (Hdr->Header.OemId));
    CopyMem ((VOID *)&Hdr->Header.OemTableId, ACPI_OEM_TABLE_ID, sizeof (Hdr->Header.OemTableId));
    Hdr->Header.OemRevision = 0x00000001;
    CopyMem ((VOID *)&Hdr->Header.CreatorId, ACPI_CREATOR_ID, sizeof (Hdr->Header.CreatorId));
    Hdr->Header.CreatorRevision = ACPI_CREATOR_REVISION;
    Hdr->NumberOfRimtNodes      = 2;  // IOMMU node + PCIe root complex node
    Hdr->OffsetToRimtNodeArray  = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
    Hdr->Reserved               = 0;
    Ptr                        += sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
  }

  //
  // IOMMU node (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE, type RimtNodeIommu).
  //
  IommuNodeOffset = (UINT32)(Ptr - Buffer);
  {
    EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE  *Node =
      (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE *)Ptr;

    Node->Header.Type     = (UINT8)RimtNodeIommu;
    Node->Header.Revision = EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE_VERSION;
    Node->Header.Length   = (UINT16)IommuNodeSize;
    Node->Header.Reserved = 0;
    Node->Header.Id       = 0;
    CopyMem (&Node->HardwareId, RIMT_IOMMU_HARDWARE_ID, sizeof (Node->HardwareId));
    Node->BaseAddress              = Topo->IommuBase;
    Node->Flags                    = 0;
    Node->ProximityDomain          = 0;
    Node->PcieSegmentNumber        = 0;
    Node->PcieBdf                  = 0;
    Node->NumberOfInterruptWires   = 0;
    Node->InterruptWireArrayOffset = 0;
    Ptr                           += IommuNodeSize;
  }

  //
  // PCIe Root Complex node; its mappings point to the IOMMU node above.
  {
    EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE  *Node =
      (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE *)Ptr;
    EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE  *Map;

    Node->Header.Type          = (UINT8)RimtNodePcieRc;
    Node->Header.Revision      = EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE_VERSION;
    Node->Header.Length        = (UINT16)PcieNodeSize;
    Node->Header.Reserved      = 0;
    Node->Header.Id            = 1;
    Node->Flags                = 0;
    Node->PcieSegmentNumber    = 0;
    Node->IdMappingArrayOffset = (MappingCount == 0) ? 0 :
                                 (UINT16)sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE);
    Node->NumberOfIdMappings = (UINT16)MappingCount;

    Ptr += sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE);
    for (MappingIndex = 0; MappingIndex < MappingCount; MappingIndex++) {
      Map                          = (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)Ptr;
      Map->SourceIdBase            = Mappings[MappingIndex].SourceIdBase;
      Map->NumberOfIDs             = Mappings[MappingIndex].NumberOfIds;
      Map->DestinationDeviceIdBase = Mappings[MappingIndex].DestinationDeviceIdBase;
      Map->DestinationIommuOffset  = IommuNodeOffset;
      Map->Flags                   = 0;
      Ptr                         += sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE);
    }
  }

  AcpiTableChecksum (Buffer, TableSize);

  Status = AcpiTable->InstallAcpiTable (
                        AcpiTable,
                        (EFI_ACPI_COMMON_HEADER *)Buffer,
                        TableSize,
                        &TableKey
                        );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: Failed to install RIMT: %r\n", __func__, Status));
  } else {
    DEBUG ((
      DEBUG_INFO,
      "%a: RIMT installed (IommuBase=0x%lx, PCIe mappings=%u)\n",
      __func__,
      Topo->IommuBase,
      (UINT32)MappingCount
      ));
  }

  FreePool (Buffer);
  return Status;
}
