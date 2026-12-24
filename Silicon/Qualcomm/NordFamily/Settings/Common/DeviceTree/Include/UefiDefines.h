/** @file
  UEFI DeviceTree definitions used by the DeviceTree preprocessor.

  These numeric aliases mirror the EDK II and Qualcomm enum and macro
  definitions used by the UEFI memory map. They are kept as preprocessor
  definitions because the DeviceTree compiler cannot consume C declarations.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

/** Numeric DeviceTree alias for the EDK II system-memory resource type. */
#define EFI_RESOURCE_SYSTEM_MEMORY  0x00000000

/** Numeric DeviceTree alias for the EDK II memory-mapped-I/O resource type. */
#define EFI_RESOURCE_MEMORY_MAPPED_IO  0x00000001

/** Numeric DeviceTree alias for the EDK II I/O resource type. */
#define EFI_RESOURCE_IO  0x00000002

/** Numeric DeviceTree alias for the EDK II firmware-device resource type. */
#define EFI_RESOURCE_FIRMWARE_DEVICE  0x00000003

/** Numeric DeviceTree alias for the EDK II memory-mapped-I/O-port resource type. */
#define EFI_RESOURCE_MEMORY_MAPPED_IO_PORT  0x00000004

/** Numeric DeviceTree alias for the EDK II reserved-memory resource type. */
#define EFI_RESOURCE_MEMORY_RESERVED  0x00000005

/** Numeric DeviceTree alias for the EDK II reserved-I/O resource type. */
#define EFI_RESOURCE_IO_RESERVED  0x00000006

/** Numeric DeviceTree alias for the EDK II unaccepted-memory resource type. */
#define EFI_RESOURCE_MEMORY_UNACCEPTED  0x00000007

/** Numeric DeviceTree alias for the EDK II maximum resource-type value. */
#define EFI_RESOURCE_MAX_MEMORY_TYPE  0x00000008

/** Numeric DeviceTree alias for the Qualcomm AddMem HOB option. */
#define AddMem  0x0

/** Numeric DeviceTree alias for the Qualcomm non-debug AddMem HOB option. */
#define AddMemForNonDebugMode  0x1

/** Numeric DeviceTree alias for the Qualcomm non-debug/non-crash AddMem option. */
#define AddMemForNonDebugOrNonCrashMode  0x2

/** Numeric DeviceTree alias for the Qualcomm non-crash reserve-memory option. */
#define ReserveMemForNonCrashMode  0x3

/** Numeric DeviceTree alias for the Qualcomm no-build-HOB option. */
#define NoBuildHob  0x4

/** Numeric DeviceTree alias for the Qualcomm peripheral-HOB option. */
#define AddPeripheral  0x5

/** Numeric DeviceTree alias for the Qualcomm HOB-only/no-cache option. */
#define HobOnlyNoCacheSetting  0x6

/** Numeric DeviceTree alias for the Qualcomm cache-carveout-only option. */
#define CacheSettingCarveOutOnly  0x7

/** Numeric DeviceTree alias for the Qualcomm allocation-only option. */
#define AllocOnly  0x8

/** Numeric DeviceTree alias for the Qualcomm no-map option. */
#define NoMap  0x9

/** Numeric DeviceTree alias for the Qualcomm dynamic-memory option. */
#define AddDynamicMem  0xA

/** Numeric DeviceTree alias for the Qualcomm invalid HOB-build error value. */
#define ErrorBuildHob  99

/** Numeric DeviceTree alias for the UEFI reserved-memory type. */
#define EfiReservedMemoryType  0x00

/** Numeric DeviceTree alias for the UEFI loader-code memory type. */
#define EfiLoaderCode  0x01

/** Numeric DeviceTree alias for the UEFI loader-data memory type. */
#define EfiLoaderData  0x02

/** Numeric DeviceTree alias for the UEFI boot-services-code memory type. */
#define EfiBootServicesCode  0x03

/** Numeric DeviceTree alias for the UEFI boot-services-data memory type. */
#define EfiBootServicesData  0x04

/** Numeric DeviceTree alias for the UEFI runtime-services-code memory type. */
#define EfiRuntimeServicesCode  0x05

/** Numeric DeviceTree alias for the UEFI runtime-services-data memory type. */
#define EfiRuntimeServicesData  0x06

/** Numeric DeviceTree alias for the UEFI conventional-memory type. */
#define EfiConventionalMemory  0x07

/** Numeric DeviceTree alias for the UEFI unusable-memory type. */
#define EfiUnusableMemory  0x08

/** Numeric DeviceTree alias for the UEFI ACPI-reclaim memory type. */
#define EfiACPIReclaimMemory  0x09

/** Numeric DeviceTree alias for the UEFI ACPI-memory-NVS type. */
#define EfiACPIMemoryNVS  0x0A

/** Numeric DeviceTree alias for the UEFI memory-mapped-I/O type. */
#define EfiMemoryMappedIO  0x0B

/** Numeric DeviceTree alias for the UEFI memory-mapped-I/O-port type. */
#define EfiMemoryMappedIOPortSpace  0x0C

/** Numeric DeviceTree alias for the UEFI processor-specific memory type. */
#define EfiPalCode  0x0D

/** Numeric DeviceTree alias for the UEFI persistent-memory type. */
#define EfiPersistentMemory  0x0E

/** Numeric DeviceTree alias for the UEFI unaccepted-memory type. */
#define EfiUnacceptedMemoryType  0x0F

/** Numeric DeviceTree alias for the UEFI maximum memory-type value. */
#define EfiMaxMemoryType  0x10

/** Numeric DeviceTree alias for uncached, unbuffered ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_UNCACHED_UNBUFFERED  0x00

/** Numeric DeviceTree alias for write-back ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_WRITE_BACK  0x01

/** Numeric DeviceTree alias for non-shareable write-back ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_WRITE_BACK_NONSHAREABLE  0x02

/** Numeric DeviceTree alias for read-only write-back ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_WRITE_BACK_RO  0x03

/** Numeric DeviceTree alias for execute-protected write-back ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_WRITE_BACK_XP  0x04

/** Numeric DeviceTree alias for write-through ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_WRITE_THROUGH  0x05

/** Numeric DeviceTree alias for device ARM memory. */
#define ARM_MEMORY_REGION_ATTRIBUTE_DEVICE  0x06

/** Numeric DeviceTree alias for the resource-present attribute. */
#define EFI_RESOURCE_ATTRIBUTE_PRESENT  0x00000001

/** Numeric DeviceTree alias for the resource-initialized attribute. */
#define EFI_RESOURCE_ATTRIBUTE_INITIALIZED  0x00000002

/** Numeric DeviceTree alias for the resource-tested attribute. */
#define EFI_RESOURCE_ATTRIBUTE_TESTED  0x00000004

/** Numeric DeviceTree alias for the resource-read-protected attribute. */
#define EFI_RESOURCE_ATTRIBUTE_READ_PROTECTED  0x00000080

/** Numeric DeviceTree alias for the resource-write-protected attribute. */
#define EFI_RESOURCE_ATTRIBUTE_WRITE_PROTECTED  0x00000100

/** Numeric DeviceTree alias for the resource-execution-protected attribute. */
#define EFI_RESOURCE_ATTRIBUTE_EXECUTION_PROTECTED  0x00000200

/** Numeric DeviceTree alias for the persistent-resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_PERSISTENT  0x00800000

/** Numeric DeviceTree alias for the single-bit ECC attribute. */
#define EFI_RESOURCE_ATTRIBUTE_SINGLE_BIT_ECC  0x00000008

/** Numeric DeviceTree alias for the multiple-bit ECC attribute. */
#define EFI_RESOURCE_ATTRIBUTE_MULTIPLE_BIT_ECC  0x00000010

/** Numeric DeviceTree alias for the first reserved ECC attribute. */
#define EFI_RESOURCE_ATTRIBUTE_ECC_RESERVED_1  0x00000020

/** Numeric DeviceTree alias for the second reserved ECC attribute. */
#define EFI_RESOURCE_ATTRIBUTE_ECC_RESERVED_2  0x00000040

/** Numeric DeviceTree alias for the uncacheable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_UNCACHEABLE  0x00000400

/** Numeric DeviceTree alias for the write-combineable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_WRITE_COMBINEABLE  0x00000800

/** Numeric DeviceTree alias for the write-through-cacheable attribute. */
#define EFI_RESOURCE_ATTRIBUTE_WRITE_THROUGH_CACHEABLE  0x00001000

/** Numeric DeviceTree alias for the write-back-cacheable attribute. */
#define EFI_RESOURCE_ATTRIBUTE_WRITE_BACK_CACHEABLE  0x00002000

/** Numeric DeviceTree alias for the 16-bit-I/O resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_16_BIT_IO  0x00004000

/** Numeric DeviceTree alias for the 32-bit-I/O resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_32_BIT_IO  0x00008000

/** Numeric DeviceTree alias for the 64-bit-I/O resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_64_BIT_IO  0x00010000

/** Numeric DeviceTree alias for the uncached-exported resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_UNCACHED_EXPORTED  0x00020000

/** Numeric DeviceTree alias for the read-protectable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_READ_PROTECTABLE  0x00100000

/** Numeric DeviceTree alias for the write-protectable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_WRITE_PROTECTABLE  0x00200000

/** Numeric DeviceTree alias for the execution-protectable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_EXECUTION_PROTECTABLE  0x00400000

/** Numeric DeviceTree alias for the persistable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_PERSISTABLE  0x01000000

/** Numeric DeviceTree alias for the read-only-protected resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_READ_ONLY_PROTECTED  0x00040000

/** Numeric DeviceTree alias for the read-only-protectable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_READ_ONLY_PROTECTABLE  0x00080000

/** Numeric DeviceTree alias for the encrypted resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_ENCRYPTED  0x04000000

/** Numeric DeviceTree alias for the special-purpose resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_SPECIAL_PURPOSE  0x08000000

/** Numeric DeviceTree alias for the hot-pluggable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_HOT_PLUGGABLE  0x10000000

/** Numeric DeviceTree alias for the more-reliable resource attribute. */
#define EFI_RESOURCE_ATTRIBUTE_MORE_RELIABLE  0x02000000

/** Resource settings and capabilities for system-memory regions. */
#define SYSTEM_MEMORY_RESOURCE_ATTR_SETTINGS_CAPABILITIES  \
  (EFI_RESOURCE_ATTRIBUTE_PRESENT |                        \
   EFI_RESOURCE_ATTRIBUTE_INITIALIZED |                    \
   EFI_RESOURCE_ATTRIBUTE_TESTED |                         \
   EFI_RESOURCE_ATTRIBUTE_UNCACHEABLE |                    \
   EFI_RESOURCE_ATTRIBUTE_WRITE_COMBINEABLE |              \
   EFI_RESOURCE_ATTRIBUTE_WRITE_THROUGH_CACHEABLE |        \
   EFI_RESOURCE_ATTRIBUTE_WRITE_BACK_CACHEABLE |           \
   EFI_RESOURCE_ATTRIBUTE_EXECUTION_PROTECTABLE |          \
   EFI_RESOURCE_ATTRIBUTE_READ_PROTECTABLE |               \
   EFI_RESOURCE_ATTRIBUTE_WRITE_PROTECTABLE)
