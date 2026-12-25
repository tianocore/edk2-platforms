/** @file
  Public definitions for the PlatformInfo driver.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Id  - Identifier
    - Oem - Original Equipment Manufacturer
**/

#pragma once

#include <Base.h>

#define PLATFORM_INFO_VERSION(Major, Minor)       (((Major) << 16) | (Minor))
#define PLATFORM_INFO_GET_MAJOR_VERSION(Version)  (((Version) >> 16) & 0xF)
#define PLATFORM_INFO_GET_MINOR_VERSION(Version)  ((Version) & 0xF)

#define PLATFORM_INFO_MAX_TYPE_LENGTH  16

/**
  Target type of the device on which the Platform is running.
**/
typedef enum {
  PlatformInfoTypeUnknown     = 0x00,     ///< Unknown target device.
  PlatformInfoTypeCdp         = 0x01,     ///< CDP device.
  PlatformInfoTypeFfa         = 0x02,     ///< Form-fit accurate device.
  PlatformInfoTypeFluid       = 0x03,     ///< Forward-looking user interface demonstration device.
  PlatformInfoTypeOem         = 0x05,     ///< Original equipment manufacturer device.
  PlatformInfoTypeQt          = 0x06,     ///< Qualcomm tablet device.
  PlatformInfoTypeMtp         = 0x08,     ///< MTP device.
  PlatformInfoTypeLiquid      = 0x09,     ///< LiQUID device.
  PlatformInfoTypeDragonboard = 0x0A,     ///< DragonBoard device.
  PlatformInfoTypeQrd         = 0x0B,     ///< QRD device.
  PlatformInfoTypeEvb         = 0x0C,     ///< EVB device.
  PlatformInfoTypeHrd         = 0x0D,     ///< HRD device.
  PlatformInfoTypeDtv         = 0x0E,     ///< DTV device.
  PlatformInfoTypeRumi        = 0x0F,     ///< Target is on Rumi (ASIC emulation).
  PlatformInfoTypeVirtio      = 0x10,     ///< Target is on Virtio (system-level simulation).
  PlatformInfoTypeGobi        = 0x11,     ///< Gobi device.
  PlatformInfoTypeCbh         = 0x12,     ///< CBH device.
  PlatformInfoTypeBts         = 0x13,     ///< BTS device.
  PlatformInfoTypeXpm         = 0x14,     ///< XPM device.
  PlatformInfoTypeRcm         = 0x15,     ///< RCM device.
  PlatformInfoTypeDma         = 0x16,     ///< DMA device.
  PlatformInfoTypeStp         = 0x17,     ///< STP device.
  PlatformInfoTypeSbc         = 0x18,     ///< SBC device.
  PlatformInfoTypeAdp         = 0x19,     ///< ADP device.
  PlatformInfoTypeChi         = 0x1A,     ///< CHI device.
  PlatformInfoTypeSdp         = 0x1B,     ///< SDP device.
  PlatformInfoTypeRrp         = 0x1C,     ///< RRP device.
  PlatformInfoTypeCls         = 0x1D,     ///< CLS device.
  PlatformInfoTypeTtp         = 0x1E,     ///< TTP device.
  PlatformInfoTypeHdk         = 0X1F,     ///< HDK device.
  PlatformInfoTypeIot         = 0X20,     ///< IOT device.
  PlatformInfoTypeAtp         = 0X21,     ///< ATP device.
  PlatformInfoTypeIdp         = 0X22,     ///< IDP device.
  PlatformInfoTypeAedk        = 0x23,     ///< AEDK device.
  PlatformInfoTypeWdp         = 0x24,     ///< WDP device.
  PlatformInfoTypeQam         = 0x25,     ///< QAM device.
  PlatformInfoTypeQxr         = 0x26,     ///< QXR device.
  PlatformInfoTypeX100        = 0x27,     ///< PCIe card.
  PlatformInfoTypeCrd         = 0x28,     ///< Compute Reference Device.
  PlatformInfoTypeQqvp        = 0x29,     ///< Qualcomm QEMU Virtual Platform.
  PlatformInfoTypeDcp         = 0x2A,     ///< Data-Center Platform.
  PlatformInfoTypeQcb         = 0x2B,     ///< Qualcomm Compute Board.
  PlatformInfoTypeQar         = 0x2C,     ///< Augmented reality platform.
  PlatformInfoTypeWrd         = 0x2D,     ///< Wearable reference platform.
  PlatformInfoTypeCome        = 0x2E,     ///< COM Express platform.
  PlatformInfoTypeEvk         = 0x2F,     ///< Evaluation kit platform.
  PlatformInfoTypeTdp         = 0x30,     ///< Telematics development platform.
  PlatformInfoTypeOmtp        = 0x31,     ///< Open MTP device.
  PlatformInfoTypeOrd         = 0x35,     ///< Oem Reference Design platform.
  PlatformInfoNumTypes,                   ///< Number of known targets, including unknown.

  PlatformInfoType32Bits = 0x7FFFFFFF     ///< Force the enumeration to 32 bits.
} PLATFORM_INFO_PLATFORM_TYPE;

/**
  Keys to get data out of the CDT.
**/
typedef enum {
  PlatformInfoKeyUnknown    = 0x00,     ///< Unknown key.
  PlatformInfoKeyDdrFreq    = 0x01,     ///< DDR frequency key.
  PlatformInfoKeyGfxFreq    = 0x02,     ///< Graphics frequency key.
  PlatformInfoKeyCameraFreq = 0x03,     ///< Camera frequency key.
  PlatformInfoKeyFusion     = 0x04,     ///< Fusion key.
  PlatformInfoKeyCust       = 0x05,     ///< Customer data key.
  PlatformInfoKeyNandScrub  = 0x06,     ///< NAND scrub key.
  PlatformInfoKeySlt        = 0x07,     ///< SLT key.
  PlatformInfoKeyPmic       = 0x08,     ///< PMIC key.
  PlatformInfoKeyPowerGrid  = 0x09,     ///< Power grid key.

  PlatformInfoNumKeys,                  ///< Number of defined keys.
  PlatformInfoKey32Bits = 0x7FFFFFFF    ///< Force the enumeration to 32 bits.
} PLATFORM_INFO_KEY_TYPE;

/**
  Stores the target platform, the platform version, and the
  platform subtype.
**/
typedef struct {
  PLATFORM_INFO_PLATFORM_TYPE    PlatformType; ///< Type of the current target.
  UINT32                         Version;      ///< Version of the Platform in use.
  UINT32                         Subtype;      ///< Sub-type of the Platform.
  BOOLEAN                        Fusion;       ///< TRUE if Fusion; FALSE otherwise.
  UINT32                         OemVariantId; ///< OEM variant ID.
} PLATFORM_INFO_PLATFORM_INFO_TYPE;
