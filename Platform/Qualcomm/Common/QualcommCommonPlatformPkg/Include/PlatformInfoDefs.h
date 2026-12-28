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
#include <ChipPlatformInfoSmem.h>

#define PLATFORM_INFO_GET_MAJOR_VERSION(Version)  (((Version) >> 16) & 0xF)
#define PLATFORM_INFO_GET_MINOR_VERSION(Version)  ((Version) & 0xF)

#define PLATFORM_INFO_MAX_TYPE_LENGTH  16

/**
  Keys to get data out of the CDT.
**/
typedef enum {
  PlatformInfoKeyUnknown    = 0x00,
  PlatformInfoKeyDdrFreq    = 0x01,
  PlatformInfoKeyGfxFreq    = 0x02,
  PlatformInfoKeyCameraFreq = 0x03,
  PlatformInfoKeyFusion     = 0x04,
  PlatformInfoKeyCust       = 0x05,
  PlatformInfoKeyNandScrub  = 0x06,
  PlatformInfoKeySlt        = 0x07,
  PlatformInfoKeyPmic       = 0x08,
  PlatformInfoKeyPowerGrid  = 0x09,

  PlatformInfoNumKeys,

  PlatformInfoKey32Bits = 0x7FFFFFFF
} PLATFORM_INFO_KEY_TYPE;

/**
  Stores the target platform, the platform version, and the
  platform subtype.
**/
typedef struct {
  PLATFORM_INFO_PLATFORM_TYPE    PlatformType; /**< Type of the current target. */
  UINT32                         Version;      /**< Version of the platform in use. */
  UINT32                         Subtype;      /**< Sub-type of the platform. */
  BOOLEAN                        Fusion;       /**< TRUE if Fusion; FALSE otherwise. */
  UINT32                         OemVariantId; /**< OEM variant ID. */
} PLATFORM_INFO_PLATFORM_INFO_TYPE;
