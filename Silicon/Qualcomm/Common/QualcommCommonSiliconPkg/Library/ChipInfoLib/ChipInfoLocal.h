/** @file
  Internal function and data structure declarations for ChipInfo
  shared across all images.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Qfprom    - Qualcomm Fuse Programmable Read-Only Memory
    - Qultivate - Qualcomm Cultivate, the part binning/SKU fuse system
**/

#pragma once

#include <Base.h>
#include <Protocol/ChipInfoProtocolTypes.h>
#include <Library/ChipInfoLib.h>
#include <ChipPlatformInfoSmem.h>

/**
  CHIP_INFO_TYPE

  Container for all chip info
**/
typedef struct {
  BOOLEAN                          InitComplete;                          ///< Driver has been initialized
  UINT32                           RawPartNum;                            ///< JTAG ID/Device Number
  CHIP_INFO_ID_TYPE                ChipInfoId;                            ///< Sequential ID, unique across all chips
  CHIP_INFO_VERSION_TYPE           Version;                               ///< Major and Minor versions
  UINT32                           RevNumber;                             ///< HW revision (e.g. 0=v1.0, 1=v1.1, 2=v2.0)
  CHIP_INFO_FAMILY_TYPE            FamilyId;                              ///< Internal family (distinct from arch family)
  UINT32                           FamilyDeviceId;                        ///< Device ID, unique within this family
  UINT32                           RawFamilyId;                           ///< Architectural family number
  CHIP_INFO_FOUNDRY_ID_TYPE        FoundryId;                             ///< Foundry in which the chip was manufactured
  CHIP_INFO_SERIAL_NUM_TYPE        SerialNum;                             ///< Unique (within chip family) serial number
  CHIP_INFO_QFPROM_CHIP_ID_TYPE    QfpromChipId;                          ///< Chip ID read from QFPROM fuses
  CHIP_INFO_MODEM_TYPE             ModemSupported;                        ///< Whether modem hardware is supported
  CHAR8                            ChipIdString[CHIP_INFO_MAX_ID_LENGTH]; ///< The chip's name as a string, e.g. "MSM8998"
  UINT32                           NumClusters;                           ///< Number of CPU clusters
  UINT32                           *CpuClusters;                          ///< Bitmask of disabled CPU cores, per cluster
  UINT32                           DisabledFeatures[ChipInfoNumParts];    ///< Fuse data for supported parts (cam/video/etc)
  CHIP_INFO_FEATURE_CODE_TYPE      FeatureCode;                           ///< Feature Code enum for this device
  CHIP_INFO_P_CODE_TYPE            PCode;                                 ///< PCode enum for this device
  UINT32                           NumFunctionalClusters;                 ///< Number of clusters with >=1 functional core
  UINT32                           BootCluster;                           ///< zero-indexed boot cluster
  UINT32                           BootCore;                              ///< zero-indexed boot core
  UINT32                           RawPackageType;                        ///< Raw package type
  UINT32                           PartialFeatures[ChipInfoNumParts];     ///< Qultivate Fuse value for each part
  UINT32                           *NumCores;                             ///< Number of CPU cores, per cluster
  PLATFORM_INFO_PART_INFO_TYPE     *PartInfo;                             ///< Per-instance Qultivate info, all plan parts
  UINT32                           PartInfoLen;                           ///< Number of entries in PartInfo
} CHIP_INFO_CTXT_TYPE;

extern CHIP_INFO_CTXT_TYPE  mChipInfoCtx;
