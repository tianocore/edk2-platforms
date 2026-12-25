/** @file
  BaseDtFrameworkLib - real implementation.

  UEFI-style wrappers for Qualcomm DTFramework Device Tree APIs.
  Each function delegates directly to the corresponding DTFramework
  dtb_extn_* C functions declared in DTBExtnLib.h.

  The DTFramework DTBExtnLib sources (see BaseDtFrameworkLib.inf) must be
  present in the build for this implementation to link.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Uefi.h>
#include <PiPei.h>
#include <DTBExtnLib.h>
#include <Library/DebugLib.h>
#include <Library/DtFrameworkLib.h>
#include <Library/HobLib.h>
#include <Protocol/DeviceTreeExtension.h>
#include <get_dt.h>
#include <libfdt.h>

/*
 * Compile-time layout verification: DTFRAMEWORK_CHIP_PLAT_INFO is a UEFI-typed mirror
 * of chip_plat_info_property.  DtFrameworkGetDt casts between the two types, so
 * their sizes must be identical.  If DTFramework ever adds or reorders fields
 * in chip_plat_info_property this assertion will catch the mismatch at build
 * time rather than silently producing incorrect behaviour at run time.
 */
STATIC_ASSERT (
  sizeof (DTFRAMEWORK_CHIP_PLAT_INFO) == sizeof (chip_plat_info_property),
  "DTFRAMEWORK_CHIP_PLAT_INFO size mismatch with chip_plat_info_property - update DtFrameworkLib.h"
  );

/*
 * DTB_ERR_* codes in DTBDefs.h intentionally start at 1000 to stay
 * clear of libfdt's own error range.  This assertion forces a manual
 * review of that offset if libfdt's FDT_ERR_MAX is ever raised past it.
 */
STATIC_ASSERT (
  FDT_ERR_MAX < DTB_ERR_NULLPTR,
  "libfdt FDT_ERR_MAX has grown into the DTB_ERR_* range - update DTBDefs.h"
  );

/*
 * DTB_EXTN_NODE_HANDLE (DtFrameworkLib.h) and
 * dtb_extn_node_handle (DTBExtnLib.h, lowercase blob/offset members) are
 * intentionally two distinct struct definitions - the former follows EDK II
 * naming rules, the latter matches the field names the vendored DTFramework
 * C sources access directly. This assertion, together with the pointer
 * casts at each dtb_extn_* call site below, relies on the two staying
 * layout-identical instead of copying fields in and out on every call.
 */
STATIC_ASSERT (
  sizeof (DTB_EXTN_NODE_HANDLE) == sizeof (dtb_extn_node_handle),
  "DTB_EXTN_NODE_HANDLE size mismatch with dtb_extn_node_handle - update DTBDefs.h or DTBExtnLib.h"
  );

/**
  Select the best-matching DTB from a packed image.

  Thin wrapper around the DTFramework get_dt() function.
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   DtbsImageStartAddress  Base address of the packed DTB image.
  @param[in]   DtbsImageSize          Size of the packed DTB image.
  @param[in]   ChipPlatInfoProp       Chip and platform identification.
  @param[in]   PropList               Optional caller-defined property list.
  @param[in]   PropNumEntries         Number of entries in PropList.
  @param[out]  DtbAddr                Receives the selected DTB address.
  @param[out]  DtbSize                Receives the selected DTB size.

  @retval  0    DTB selected successfully.
  @retval  -1   Selection failed.

**/
INT32
EFIAPI
DtFrameworkGetDt (
  IN  UINTN                       DtbsImageStartAddress,
  IN  UINTN                       DtbsImageSize,
  IN  DTFRAMEWORK_CHIP_PLAT_INFO  *ChipPlatInfoProp,
  IN  VOID                        *PropList,
  IN  UINT32                      PropNumEntries,
  OUT UINTN                       *DtbAddr,
  OUT UINTN                       *DtbSize
  )
{
  return get_dt (
           DtbsImageStartAddress,
           (size_t)DtbsImageSize,
           (chip_plat_info_property *)ChipPlatInfoProp,
           PropList,
           PropNumEntries,
           DtbAddr,
           DtbSize
           );
}

/**
  Register a DTB blob with the DTFramework blob manager.

  Thin wrapper around dtb_extn_set_blob_handle().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]  Blob    Pointer to the device tree blob.
  @param[in]  BSize   Size of the blob in bytes.
  @param[in]  BlobId  Slot index.

  @retval  DTB_ERR_NOERROR  Handle registered successfully.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkSetBlobHandle (
  IN CONST VOID  *Blob,
  IN UINTN       BSize,
  IN INT32       BlobId
  )
{
  return dtb_extn_set_blob_handle (Blob, (size_t)BSize, BlobId);
}

/**
  Retrieve the blob pointer registered for a blob ID.

  Thin wrapper around dtb_extn_get_blob_handle().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[out]  Blob    Receives the pointer to the device tree blob.
  @param[in]   BlobId  Slot index.

  @retval  DTB_ERR_NOERROR  Blob pointer returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetBlobHandle (
  OUT CONST VOID  **Blob,
  IN  INT32       BlobId
  )
{
  return dtb_extn_get_blob_handle (Blob, BlobId);
}

/**
  Get an FDT node handle by path name.

  Thin wrapper around dtb_extn_get_node_handle().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in,out]  Node  Pointer to the DTB_EXTN_NODE_HANDLE to populate.
  @param[in]      Blob  Pointer to the device tree blob.
  @param[in]      Name  Full path of the node.

  @retval  DTB_ERR_NOERROR  Node found and handle populated.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetNodeHandle (
  IN OUT DTB_EXTN_NODE_HANDLE  *Node,
  IN     CONST VOID            *Blob,
  IN     CHAR8                 *Name
  )
{
  return dtb_extn_get_node_handle ((dtb_extn_node_handle *)Node, Blob, Name);
}

/**
  Initialize a root FDT node handle using the default registered blob.

  Uses DTB_DEFAULT_BLOB_ID to look up the blob registered via DtFrameworkSetBlobHandle().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in,out]  Node  Pointer to the DTB_EXTN_NODE_HANDLE to initialise.

  @retval  DTB_ERR_NOERROR  Handle initialised.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkInitRootHandleForDriver (
  IN OUT DTB_EXTN_NODE_HANDLE  *Node
  )
{
  /*
   * Use the by-ID variant with DTB_DEFAULT_BLOB_ID (0) to look up the blob
   * registered via DtFrameworkSetBlobHandle().  Using the explicit by-ID API
   * makes the intent unambiguous.
   */
  return dtb_extn_init_root_handle_for_driver_by_id ((dtb_extn_node_handle *)Node, DTB_DEFAULT_BLOB_ID);
}

/**
  Initialize a root FDT node handle using an explicit blob pointer.

  Thin wrapper around dtb_extn_init_root_handle_for_driver().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in,out]  Node  Pointer to the DTB_EXTN_NODE_HANDLE to initialise.
  @param[in]      Blob  Pointer to the device tree blob.

  @retval  DTB_ERR_NOERROR  Handle initialised.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkInitRootHandleForDriverByBlob (
  IN OUT DTB_EXTN_NODE_HANDLE  *Node,
  IN     CONST VOID            *Blob
  )
{
  return dtb_extn_init_root_handle_for_driver ((dtb_extn_node_handle *)Node, Blob);
}

/**
  Get the number of direct subnodes of a node.

  Thin wrapper around dtb_extn_get_count_of_subnodes().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node   Parent node handle.
  @param[out]  Count  Receives the subnode count.

  @retval  DTB_ERR_NOERROR  Count returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetCountOfSubnodes (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  OUT UINT32                *Count
  )
{
  return dtb_extn_get_count_of_subnodes ((dtb_extn_node_handle *)Node, Count);
}

/**
  Get a cached array of direct subnode handles.

  Thin wrapper around dtb_extn_get_cache_of_subnodes().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node   Parent node handle.
  @param[out]  Cache  Array of DTB_EXTN_NODE_HANDLE to populate.
  @param[in]   Count  Number of entries in Cache.

  @retval  DTB_ERR_NOERROR  Cache populated.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetCacheOfSubnodes (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  OUT DTB_EXTN_NODE_HANDLE  *Cache,
  IN  UINT32                Count
  )
{
  return dtb_extn_get_cache_of_subnodes ((dtb_extn_node_handle *)Node, (dtb_extn_node_handle *)Cache, Count);
}

/**
  Copy a node handle.

  Thin wrapper around dtb_extn_node_copy().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[out]  Dst  Destination node handle.
  @param[in]   Src  Source node handle.

  @retval  DTB_ERR_NOERROR  Node handle copied.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkNodeCopy (
  OUT DTB_EXTN_NODE_HANDLE  *Dst,
  IN  DTB_EXTN_NODE_HANDLE  *Src
  )
{
  return dtb_extn_node_copy ((dtb_extn_node_handle *)Dst, (dtb_extn_node_handle *)Src);
}

/**
  Compare two node handles.

  Thin wrapper around dtb_extn_node_cmp().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]  NodeA  First node handle.
  @param[in]  NodeB  Second node handle.

  @retval  DTB_ERR_NOERROR          NodeA and NodeB refer to the same node.
  @retval  -DTB_ERR_NODE_DIFFERENT  NodeA and NodeB refer to different nodes.
  @retval  Other                    Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkNodeCmp (
  IN  DTB_EXTN_NODE_HANDLE  *NodeA,
  IN  DTB_EXTN_NODE_HANDLE  *NodeB
  )
{
  return dtb_extn_node_cmp ((dtb_extn_node_handle *)NodeA, (dtb_extn_node_handle *)NodeB);
}

/**
  Obtain the node handle referenced by a phandle value.

  Thin wrapper around dtb_extn_get_phandle_node().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node     Node handle within the blob that contains the phandle.
  @param[in]   Phandle  Phandle value to resolve.
  @param[out]  Pnode    Receives the handle of the node identified by Phandle.

  @retval  DTB_ERR_NOERROR  Node found and handle populated.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetPhandleNode (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  UINT32                Phandle,
  OUT DTB_EXTN_NODE_HANDLE  *Pnode
  )
{
  return dtb_extn_get_phandle_node ((dtb_extn_node_handle *)Node, Phandle, (dtb_extn_node_handle *)Pnode);
}

/**
  Get a register (address/size pair) property from a node.

  Thin wrapper around dtb_extn_get_reg().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node      Node handle.
  @param[in]   RegName   Name of the reg-names entry, or NULL.
  @param[in]   RegIndex  Zero-based index into the reg array.
  @param[in]   AddrCode  Address cell size code.
  @param[in]   SizeCode  Size cell size code.
  @param[out]  RegPaddr  Receives the physical base address.
  @param[out]  RegSize   Receives the region size.

  @retval  DTB_ERR_NOERROR  Register entry returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetReg (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CHAR8                 *RegName,
  IN  INT32                 RegIndex,
  IN  INT32                 AddrCode,
  IN  INT32                 SizeCode,
  OUT UINT64                *RegPaddr,
  OUT UINT64                *RegSize
  )
{
  return dtb_extn_get_reg ((dtb_extn_node_handle *)Node, RegName, RegIndex, AddrCode, SizeCode, RegPaddr, RegSize);
}

/**
  Get the byte size of a named property.

  Thin wrapper around dtb_extn_get_prop_size().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node      Node handle.
  @param[in]   PropName  Property name.
  @param[out]  Size      Receives the property size in bytes.

  @retval  DTB_ERR_NOERROR  Size returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetPropSize (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CONST CHAR8           *PropName,
  OUT UINT32                *Size
  )
{
  return dtb_extn_get_prop_size ((dtb_extn_node_handle *)Node, PropName, Size);
}

/**
  Get a UINT8 property value from a node.

  Thin wrapper around dtb_extn_get_uint8_prop().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node      Node handle.
  @param[in]   PropName  Property name.
  @param[out]  Value     Receives the UINT8 value.

  @retval  DTB_ERR_NOERROR  Value returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetUint8Prop (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CONST CHAR8           *PropName,
  OUT UINT8                 *Value
  )
{
  return dtb_extn_get_uint8_prop ((dtb_extn_node_handle *)Node, PropName, Value);
}

/**
  Get a UINT32 property value from a node.

  Thin wrapper around dtb_extn_get_uint32_prop().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node      Node handle.
  @param[in]   PropName  Property name.
  @param[out]  Value     Receives the UINT32 value.

  @retval  DTB_ERR_NOERROR  Value returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetUint32Prop (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CONST CHAR8           *PropName,
  OUT UINT32                *Value
  )
{
  return dtb_extn_get_uint32_prop ((dtb_extn_node_handle *)Node, PropName, Value);
}

/**
  Get a list of UINT32 property values from a node.

  Thin wrapper around dtb_extn_get_uint32_prop_list().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node      Node handle.
  @param[in]   PropName  Property name.
  @param[out]  PropList  Buffer to receive the UINT32 values.
  @param[in]   Size      Size of PropList in bytes.

  @retval  DTB_ERR_NOERROR  Values returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetUint32PropList (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CONST CHAR8           *PropName,
  OUT UINT32                *PropList,
  IN  UINT32                Size
  )
{
  return dtb_extn_get_uint32_prop_list ((dtb_extn_node_handle *)Node, PropName, PropList, Size);
}

/**
  Get a UINT64 property value from a node.

  Thin wrapper around dtb_extn_get_uint64_prop().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node      Node handle.
  @param[in]   PropName  Property name.
  @param[out]  Value     Receives the UINT64 value.

  @retval  DTB_ERR_NOERROR  Value returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetUint64Prop (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CONST CHAR8           *PropName,
  OUT UINT64                *Value
  )
{
  return dtb_extn_get_uint64_prop ((dtb_extn_node_handle *)Node, PropName, Value);
}

/**
  Get a string (or string list) property from a node.

  Thin wrapper around dtb_extn_get_string_prop_list().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node        Node handle.
  @param[in]   PropName    Property name.
  @param[out]  StringList  Buffer to receive the string data.
  @param[in]   Size        Size of StringList in bytes.

  @retval  DTB_ERR_NOERROR  Strings returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetStringPropList (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  IN  CONST CHAR8           *PropName,
  OUT CHAR8                 *StringList,
  IN  UINT32                Size
  )
{
  return dtb_extn_get_string_prop_list ((dtb_extn_node_handle *)Node, PropName, StringList, Size);
}

/**
  Get the total byte size needed to hold all property names of a node.

  Thin wrapper around dtb_extn_get_prop_names_size_of_node().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node  Node handle.
  @param[out]  Size  Receives the required buffer size in bytes.

  @retval  DTB_ERR_NOERROR  Size returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetPropNamesSizeOfNode (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  OUT UINT32                *Size
  )
{
  return dtb_extn_get_prop_names_size_of_node ((dtb_extn_node_handle *)Node, Size);
}

/**
  Get all property names of a node into a caller-supplied buffer.

  Thin wrapper around dtb_extn_get_prop_names_of_node().
  See DtFrameworkLib.h for full parameter and return value documentation.

  @param[in]   Node       Node handle.
  @param[out]  PropNames  Buffer to receive the packed name strings.
  @param[in]   Size       Size of PropNames in bytes.

  @retval  DTB_ERR_NOERROR  Names returned.
  @retval  Other            Error code from DTFramework.

**/
INT32
EFIAPI
DtFrameworkGetPropNamesOfNode (
  IN  DTB_EXTN_NODE_HANDLE  *Node,
  OUT CHAR8                 *PropNames,
  IN  UINT32                Size
  )
{
  return dtb_extn_get_prop_names_of_node ((dtb_extn_node_handle *)Node, PropNames, Size);
}

/**
  Static wrapper: DTB_INIT_ROOT_HANDLE_FOR_DRIVER takes only (Node) but
  dtb_extn_init_root_handle_for_driver_by_id takes (Node, BlobId).

  @param[in,out]  Node  Pointer to the FDT node handle to initialise.

  @retval  DTB_ERR_NOERROR  Handle initialised using DTB_DEFAULT_BLOB_ID.
  @retval  Other            Error code from DTFramework.

**/
STATIC INT32
DtFrameworkProtocolInitRootHandleForDriver (
  IN OUT DTB_EXTN_NODE_HANDLE  *Node
  )
{
  return dtb_extn_init_root_handle_for_driver_by_id ((dtb_extn_node_handle *)Node, DTB_DEFAULT_BLOB_ID);
}

/**
  Static wrapper: DTB_GET_NODE_HANDLE takes (Node, Name) but
  dtb_extn_get_node_handle takes (Node, Blob, Name).  Retrieve the default
  blob via dtb_extn_get_blob_handle and forward the call.

  @param[in,out]  Node  Pointer to the FDT node handle to populate.
  @param[in]      Name  Full path of the node.

  @retval  DTB_ERR_NOERROR   Node found and handle populated.
  @retval  -DTB_ERR_NULLPTR  Node or Name is NULL.
  @retval  Other             Error code from DTFramework.

**/
STATIC INT32
DtFrameworkProtocolGetNodeHandle (
  IN OUT DTB_EXTN_NODE_HANDLE  *Node,
  IN CHAR8                     *Name
  )
{
  CONST VOID  *Blob;
  INT32       Ret;

  if ((Node == NULL) || (Name == NULL)) {
    return -DTB_ERR_NULLPTR;
  }

  Blob = NULL;
  Ret  = dtb_extn_get_blob_handle (&Blob, DTB_DEFAULT_BLOB_ID);
  if (Ret != 0) {
    return Ret;
  }

  return dtb_extn_get_node_handle ((dtb_extn_node_handle *)Node, Blob, Name);
}

/**
  Build a PEI GUID HOB containing a pointer to the populated
  DTB_EXTN_PROTOCOL interface.

  @retval  EFI_SUCCESS           HOB built successfully.
  @retval  EFI_OUT_OF_RESOURCES  The HOB could not be allocated.

**/
EFI_STATUS
EFIAPI
DtFrameworkPublishDtbExtnIntfHob (
  VOID
  )
{
  STATIC DTB_EXTN_PROTOCOL  DtbExtnProtocol;
  DTB_EXTN_PROTOCOL         *DtbExtnProtocolPtr;

  //
  // Populate the protocol vtable with DTFramework C function pointers.
  // Wrapper functions are used where the protocol signature differs from
  // the underlying DTFramework function signature.
  //
  DtbExtnProtocol.Version                               = DTB_EXTN_PROTOCOL_VERSION;
  DtbExtnProtocol.DtbExtnInitRootHandleForDriver        = (DTB_INIT_ROOT_HANDLE_FOR_DRIVER)DtFrameworkProtocolInitRootHandleForDriver;
  DtbExtnProtocol.DtbExtnGetNameIndex                   = (DTB_GET_NAME_INDEX)dtb_extn_get_name_index;
  DtbExtnProtocol.DtbExtnGetNextNodeHandleForCompatible =
    (DTB_GET_NEXT_NODE_HANDLE_FOR_COMPATIBLE)dtb_extn_get_next_node_handle_for_compatible;
  DtbExtnProtocol.DtbExtnGetReg                  = (DTB_GET_REG)dtb_extn_get_reg;
  DtbExtnProtocol.DtbExtnGetCountOfSubnodes      = (DTB_GET_COUNT_OF_SUBNODES)dtb_extn_get_count_of_subnodes;
  DtbExtnProtocol.DtbExtnGetNodeHandle           = (DTB_GET_NODE_HANDLE)DtFrameworkProtocolGetNodeHandle;
  DtbExtnProtocol.DtbExtnGetParentNode           = (DTB_GET_PARENT_NODE)dtb_extn_get_parent_node;
  DtbExtnProtocol.DtbExtnGetPhandleNode          = (DTB_GET_PHANDLE_NODE)dtb_extn_get_phandle_node;
  DtbExtnProtocol.DtbExtnGetPropNamesOfNode      = (DTB_GET_PROP_NAMES_OF_NODE)dtb_extn_get_prop_names_of_node;
  DtbExtnProtocol.DtbExtnGetPropNamesSizeOfNode  = (DTB_GET_PROP_NAMES_SIZE_OF_NODE)dtb_extn_get_prop_names_size_of_node;
  DtbExtnProtocol.DtbExtnGetPropValuesOfNode     = (DTB_GET_PROP_VALUES_OF_NODE)dtb_extn_get_prop_values_of_node;
  DtbExtnProtocol.DtbExtnGetPropValuesSizeOfNode =
    (DTB_GET_PROP_VALUES_SIZE_OF_NODE)dtb_extn_get_prop_values_size_of_node;
  DtbExtnProtocol.DtbExtnGetSizeOfSubnodeNames       = (DTB_GET_SIZE_OF_SUBNODE_NAMES)dtb_extn_get_size_of_subnode_names;
  DtbExtnProtocol.DtbExtnGetSubnodeNames             = (DTB_GET_SUBNODE_NAMES)dtb_extn_get_subnode_names;
  DtbExtnProtocol.DtbExtnNodeCmp                     = (DTB_NODE_CMP)dtb_extn_node_cmp;
  DtbExtnProtocol.DtbExtnNodeCopy                    = (DTB_NODE_COPY)dtb_extn_node_copy;
  DtbExtnProtocol.DtbExtnGetBooleanProp              = (DTB_GET_BOOLEAN_PROP)dtb_extn_get_boolean_prop;
  DtbExtnProtocol.DtbExtnGetPropSize                 = (DTB_GET_PROP_SIZE)dtb_extn_get_prop_size;
  DtbExtnProtocol.DtbExtnGetStringPropList           = (DTB_GET_STRING_PROP_LIST)dtb_extn_get_string_prop_list;
  DtbExtnProtocol.DtbExtnGetUint32Prop               = (DTB_GET_UINT32_PROP)dtb_extn_get_uint32_prop;
  DtbExtnProtocol.DtbExtnGetUint32PropList           = (DTB_GET_UINT32_PROP_LIST)dtb_extn_get_uint32_prop_list;
  DtbExtnProtocol.DtbExtnGetUint32PropListSlice      = (DTB_GET_UINT32_PROP_LIST_SLICE)dtb_extn_get_uint32_prop_list_slice;
  DtbExtnProtocol.DtbExtnGetUint64Prop               = (DTB_GET_UINT64_PROP)dtb_extn_get_uint64_prop;
  DtbExtnProtocol.DtbExtnGetUint64PropList           = (DTB_GET_UINT64_PROP_LIST)dtb_extn_get_uint64_prop_list;
  DtbExtnProtocol.DtbExtnGetUint8Prop                = (DTB_GET_UINT8_PROP)dtb_extn_get_uint8_prop;
  DtbExtnProtocol.DtbExtnGetUint8PropList            = (DTB_GET_UINT8_PROP_LIST)dtb_extn_get_uint8_prop_list;
  DtbExtnProtocol.DtbExtnGetUint8PropListSlice       = (DTB_GET_UINT8_PROP_LIST_SLICE)dtb_extn_get_uint8_prop_list_slice;
  DtbExtnProtocol.DtbExtnGetUint16Prop               = (DTB_GET_UINT16_PROP)dtb_extn_get_uint16_prop;
  DtbExtnProtocol.DtbExtnGetUint16PropList           = (DTB_GET_UINT16_PROP_LIST)dtb_extn_get_uint16_prop_list;
  DtbExtnProtocol.DtbExtnGetUint16PropListSlice      = (DTB_GET_UINT16_PROP_LIST_SLICE)dtb_extn_get_uint16_prop_list_slice;
  DtbExtnProtocol.DtbExtnGetCacheOfSubnodes          = (DTB_GET_CACHE_OF_SUBNODES)dtb_extn_get_cache_of_subnodes;
  DtbExtnProtocol.DtbExtnGetUint64PropListSlice      = (DTB_GET_UINT64_PROP_LIST_SLICE)dtb_extn_get_uint64_prop_list_slice;
  DtbExtnProtocol.DtbExtnSetBlobHandle               = (DTB_SET_BLOB_HANDLE)dtb_extn_set_blob_handle;
  DtbExtnProtocol.DtbExtnCheckValidBlob              = (DTB_CHECK_VALID_BLOB)dtb_extn_check_for_valid_blob;
  DtbExtnProtocol.DtbExtnMergeOverlay                = (DTB_MERGE_OVERLAY)dtb_extn_merge_overlay;
  DtbExtnProtocol.DtbExtnGetBlobHandle               = (DTB_GET_BLOB_HANDLE)dtb_extn_get_blob_handle;
  DtbExtnProtocol.DtbExtnGetBlobSize                 = (DTB_GET_BLOB_SIZE)dtb_extn_get_blob_size;
  DtbExtnProtocol.DtbExtnInitRootHandleForDriverById =
    (DTB_INIT_ROOT_HANDLE_FOR_DRIVER_BY_ID)dtb_extn_init_root_handle_for_driver_by_id;
  DtbExtnProtocol.DtbExtnGetNodeHandleByBlob           = (DTB_GET_NODE_HANDLE_BY_BLOB)dtb_extn_get_node_handle;
  DtbExtnProtocol.DtbExtnInitRootHandleForDriverByBlob =
    (DTB_INIT_ROOT_HANDLE_FOR_DRIVER_BY_BLOB)dtb_extn_init_root_handle_for_driver;
  DtbExtnProtocol.DtbExtnGetBoolProp = (DTB_GET_BOOL_PROP)dtb_extn_get_bool_prop;

  //
  // The HOB data is a pointer to the protocol structure.  DtbExtnDxe reads
  // the HOB data as a UINTN * and dereferences it to get the protocol pointer.
  //
  DtbExtnProtocolPtr = &DtbExtnProtocol;
  if (BuildGuidDataHob (&gDtbExtensionInterfaceHobGuid, &DtbExtnProtocolPtr, sizeof (DtbExtnProtocolPtr)) == NULL) {
    DEBUG ((DEBUG_ERROR, "%a: Failed to build DTB extension interface HOB\n", __func__));
    return EFI_OUT_OF_RESOURCES;
  }

  return EFI_SUCCESS;
}
