/** @file
  Shared SMEM ABI definitions for chip and platform information.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Pmic      - Power Management Integrated Circuit
    - Qfprom    - Qualcomm Fuse Programmable Read-Only Memory
    - Qultivate - Qualcomm Cultivate, the part binning/SKU fuse system
    - Smem      - Qualcomm Shared Memory
**/

#pragma once

#include <Base.h>
#include <Protocol/PlatformInfoProtocolTypes.h>

/**
  Generate a platform version number.

  This macro generates the platform version number from the specified
  major and minor numbers. For example, version 1.2 is represented by
  @code PLATFORM_INFO_VERSION (1, 2) @endcode
**/
#define PLATFORM_INFO_VERSION(Major, Minor)  (((Major) << 16) | (Minor))

/**
  Format of the PLATFORM_INFO_SMEM_TYPE structure. Minor revision ticks
  are backwards compatible.
**/
#define PLATFORM_INFO_SMEM_FORMAT  PLATFORM_INFO_VERSION (0, 23)

/**
  Length of the build ID buffer in PLATFORM_INFO_SMEM_TYPE.
**/
#define PLATFORM_INFO_SMEM_BUILD_ID_LENGTH  32

/**
  Length of the chip ID buffer in PLATFORM_INFO_SMEM_TYPE.
**/
#define PLATFORM_INFO_SMEM_MAX_CHIP_ID_LENGTH  32

/**
  Maximum number of PMIC devices in PLATFORM_INFO_SMEM_TYPE.
**/
#define PLATFORM_INFO_SMEM_MAX_PMIC_DEVICES  3

/**
  SMEM structure for PMIC information.
**/
typedef struct {
  UINT32    PmicModel;    ///< PMIC device model type, for Badger matches the revision id subtype.
  UINT32    PmicVersion;  ///< PMIC version, same format as Platform version.
} PLATFORM_INFO_SMEM_PMIC_TYPE;

/**
  Qultivate information for a part instance.
**/
typedef struct {
  UINT16    Part;
  UINT8     Instance;
  UINT8     Disabled;
  UINT32    DisabledFeatures;
} PLATFORM_INFO_PART_INFO_TYPE;

/**
  Structure for the shared memory location which is used to store
  platform, chip, build, and pmic information.
**/
typedef struct {
  UINT32                          Format;                                           ///< Format of the structure.
  UINT32                          ChipId;                                           ///< Chip ID.
  UINT32                          ChipVersion;                                      ///< Chip version.
  CHAR8                           BuildId[PLATFORM_INFO_SMEM_BUILD_ID_LENGTH];      ///< Build ID.
  UINT32                          RawChipId;                                        ///< Raw chip ID.
  UINT32                          RawChipVersion;                                   ///< Raw chip version.
  PLATFORM_INFO_PLATFORM_TYPE     PlatformType;                                     ///< Platform type.
  UINT32                          PlatformVersion;                                  ///< Platform version.
  UINT32                          Fusion;                                           ///< TRUE if Fusion; FALSE otherwise.
  UINT32                          PlatformSubtype;                                  ///< Platform subtype.
  PLATFORM_INFO_SMEM_PMIC_TYPE    Deprecated[PLATFORM_INFO_SMEM_MAX_PMIC_DEVICES];  ///< Don't use. May not contain the full list; use the array at PmicArrayOffset instead.
  UINT32                          FoundryId;                                        ///< Chip foundry ID.
  UINT32                          ChipSerial;                                       ///< Chip serial number.
  UINT32                          NumPmics;                                         ///< Number of PMICs in array.
  UINT32                          PmicArrayOffset;                                  ///< Offset from base of structure to array of PlatformInfoSmemPmicType.
  UINT32                          ChipFamily;                                       ///< Chip family.
  UINT32                          RawDeviceFamily;                                  ///< Raw device family.
  UINT32                          RawDeviceNumber;                                  ///< Raw device number.
  UINT32                          QfpromChipId;                                     ///< QFPROM chip ID.
  CHAR8                           ChipIdStr[PLATFORM_INFO_SMEM_MAX_CHIP_ID_LENGTH]; ///< Chip name.
  UINT32                          NumClusters;                                      ///< Number of clusters used by ChipInfoGetDisabledCpus.
  UINT32                          ClusterArrayOffset;                               ///< Offset from base of structure to UINT32 array of disabled CPU clusters, used by ChipInfoGetDisabledCpus.
  UINT32                          NumParts;                                         ///< Number of parts supported by ChipInfoGetDisabledFeatures.
  UINT32                          DisabledFeaturesArrayOffset;                      ///< Offset from base of structure to UINT32 array of disabled parts.
  UINT32                          ModemSupported;                                   ///< 0 if not supported, nonzero if supported.
  UINT32                          FeatureCode;                                      ///< Feature code enum for this device.
  UINT32                          PCode;                                            ///< P-Code for this device.
  UINT32                          PartNameMapOffset;                                ///< Offset from base of structure to the part name strings for the current chip.
  UINT32                          NumPartNameMappings;                              ///< Number of part name strings.
  UINT32                          OemVariantId;                                     ///< OEM variant ID.
  UINT32                          NumKvps;                                          ///< Number of KVPs.
  UINT32                          KvpsOffset;                                       ///< Offset of the KVPs.
  UINT32                          NumFunctionalClusters;                            ///< Number of clusters with at least 1 enabled core.
  UINT32                          BootCluster;                                      ///< Boot cluster index.
  UINT32                          BootCore;                                         ///< Boot core index.
  UINT32                          RawPackageType;                                   ///< Raw package type.
  UINT32                          PartialFeaturesArrayOffset;                       ///< Offset from base of structure to an array of UINT32s indexed by ChipInfoPartType. Each bit corresponds to a component of that part, with 0 = enabled/unknown and 1 = disabled.
  UINT32                          CpuCoresArrayOffset;                              ///< Offset from base of structure to UINT32 array of number of CPU cores per cluster, used by ChipInfoGetNumCpuCores.
  UINT32                          PartInstancesOffset;                              ///< Offset from socinfo base, to an array of PlatformInfoPartInfoType structures. NOT indexed by ChipInfoPartType; iterate and look for a matching .Part and .Instance.
  UINT32                          NumPartInstances;                                 ///< Length of the array at PartInstancesOffset.
} PLATFORM_INFO_SMEM_TYPE;
