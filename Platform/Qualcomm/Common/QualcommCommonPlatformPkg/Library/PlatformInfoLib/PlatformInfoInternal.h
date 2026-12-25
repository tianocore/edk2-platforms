/** @file
  Internal header file for the PlatformInfo driver.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Kvps - Key-Value PairS
**/

#pragma once

#include <Base.h>
#include <Library/PlatformInfoLib.h>

typedef struct {
  UINT32    Key;
  UINT32    Value;
} PLATFORM_INFO_KVPS_TYPE;

/**
  PlatformInfo driver context.
**/
typedef struct {
  BOOLEAN                             Initialized;
  PLATFORM_INFO_PLATFORM_INFO_TYPE    PlatformInfo;
  UINT32                              NumKvps;
  PLATFORM_INFO_KVPS_TYPE             *Kvps;
} PLATFORM_INFO_DRV_CTXT;

/**
  Returns a pointer to the driver context, initializing it if necessary.

  @return  Pointer to the driver context.
**/
PLATFORM_INFO_DRV_CTXT *
EFIAPI
PlatformInfoGetDrvCtx (
  VOID
  );
