/** @file
  This library enables Trace32 debugging on device by generating
  symbol loading scripts in DDR memory.

  Copyright (C) Qualcomm Technologies, Inc. and/or its subsidiaries.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Cmm  - TRACE32 CMM practice script
    - Ddr  - Double Data Rate memory
    - Pkg  - Package
    - Hdr  - Header
    - Sym  - Symbol
    - Cmd  - Command
    - Arch - Processor architecture
    - Pdb  - Program Database debug symbol file
**/

#include <Uefi.h>
#include <Library/ArmLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/PeCoffExtraActionLib.h>
#include <Library/PeCoffLib.h>
#include <Library/PrintLib.h>

#include "DebugPecoffExtraActionTrace32LibInternal.h"

/**
  Breakpoint target for the debugger when the stop-driver module loads.

  Spins while TRACE32 holds the trap flag at ASCII "TF", so the debugger can
  stop here; TRACE32 clears the flag to release the CPU.
**/
VOID
NOINLINE
BreakPointFunction (
  VOID
  )
{
  volatile CHAR8  *TrapFlag;

  TrapFlag = NULL;
  TrapFlag = (volatile CHAR8 *)DDR_PTR (TRAP_FLAG_OFFSET);

  // Spin while host flag is set to ASCII "TF"
  // Use barriers to ensure the CPU observes host updates on weakly-ordered ARM systems.
  while (TRUE) {
    ArmDataMemoryBarrier ();
    if (!((TrapFlag[0] == 'T') && (TrapFlag[1] == 'F'))) {
      ArmDataMemoryBarrier ();
      break;
    }
  }
}

/**
  Get pointer to CMM DDR header.

  @return  Pointer to the CMM DDR header structure.

**/
STATIC
CMM_DDR_HEADER *
CmmHdr (
  VOID
  )
{
  return (CMM_DDR_HEADER *)(CMM_DDR_BASE + HEADER_OFFSET);
}

/**
  Get pointer to CMM script data buffer.

  @return  Pointer to the script data buffer.

**/
STATIC
CHAR8 *
CmmData (
  VOID
  )
{
  return (CHAR8 *)(CMM_DDR_BASE + SCRIPT_DATA_OFFSET);
}

/**
  Initialize CMM DDR buffer if needed.

  Initializes the buffer if the header magic, version, or write offset
  is invalid.

**/
STATIC
VOID
CmmInitIfNeeded (
  VOID
  )
{
  CMM_DDR_HEADER  *Hdr;

  Hdr = CmmHdr ();

  if ((Hdr->Magic != CMM_MAGIC) ||
      (Hdr->Version != CMM_VERSION) ||
      (Hdr->WriteOffset > SCRIPT_DATA_SIZE))
  {
    // Initialize from Header onwards.
    // Preserve StopDriverName at offset 0x0.
    ZeroMem (Hdr, CMM_DDR_SIZE - HEADER_OFFSET);

    Hdr->Magic       = CMM_MAGIC;
    Hdr->Version     = CMM_VERSION;
    Hdr->WriteOffset = 0;
    Hdr->Flags       = 0;

    AsciiStrCpyS (CmmData (), SCRIPT_DATA_SIZE, SCRIPT_INIT_STR);
    Hdr->WriteOffset = (UINT32)AsciiStrLen (SCRIPT_INIT_STR);

    // Flush everything from Header onwards
    WriteBackDataCacheRange (Hdr, CMM_DDR_SIZE - HEADER_OFFSET);
  }
}

/**
  Check if the CMM script buffer contains a specific string of known length.

  @param[in]  Str     String to search for.
  @param[in]  StrLen  Length of Str (excluding null terminator).

  @retval TRUE   String found in script.
  @retval FALSE  String not found or StrLen is zero.

**/
STATIC
BOOLEAN
CmmScriptContainsStr (
  IN CONST CHAR8  *Str,
  IN UINTN        StrLen
  )
{
  CMM_DDR_HEADER  *Hdr;
  CHAR8           *Data;
  UINTN           Len;
  UINTN           Index;

  if (StrLen == 0) {
    return FALSE;
  }

  Hdr  = CmmHdr ();
  Data = CmmData ();
  Len  = (UINTN)Hdr->WriteOffset;

  if (StrLen > Len) {
    return FALSE;
  }

  for (Index = 0; Index <= Len - StrLen; Index++) {
    if (CompareMem (Data + Index, Str, StrLen) == 0) {
      return TRUE;
    }
  }

  return FALSE;
}

/**
  Append data to CMM script buffer.

  @param[in]  Src  Source data to append.
  @param[in]  Len  Length of data to append.

  @retval EFI_SUCCESS            Data appended successfully, or Len is zero.
  @retval EFI_INVALID_PARAMETER  Src is NULL.
  @retval EFI_OUT_OF_RESOURCES   The script buffer is full, or has already
                                 overflowed.

**/
STATIC
EFI_STATUS
CmmAppend (
  IN CONST CHAR8  *Src,
  IN UINTN        Len
  )
{
  CMM_DDR_HEADER  *Hdr;
  CHAR8           *Dst;
  UINTN           Capacity;

  if (Src == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (Len == 0) {
    return EFI_SUCCESS;   // Zero-length append is a no-op success
  }

  Hdr      = CmmHdr ();
  Capacity = SCRIPT_DATA_SIZE;

  if ((Hdr->Flags & CMM_FLAG_OVERFLOW) != 0) {
    return EFI_OUT_OF_RESOURCES; // Already overflowed
  }

  if ((Len > Capacity) || ((Hdr->WriteOffset + Len) > Capacity)) {
    Hdr->Flags |= CMM_FLAG_OVERFLOW;
    WriteBackDataCacheRange (Hdr, sizeof (CMM_DDR_HEADER));
    DEBUG ((DEBUG_WARN, "TRACE32: CMM script buffer overflow - symbol loading may be incomplete\n"));
    return EFI_OUT_OF_RESOURCES;
  }

  Dst = CmmData () + Hdr->WriteOffset;
  CopyMem (Dst, Src, Len);
  Hdr->WriteOffset += (UINT32)Len;

  WriteBackDataCacheRange (Hdr, sizeof (CMM_DDR_HEADER));
  WriteBackDataCacheRange (Dst, Len);

  return EFI_SUCCESS;
}

/**
  Format a string into a buffer, failing instead of truncating.

  @param[out]  Buffer        Buffer that receives the null-terminated string.
  @param[in]   BufferSize    Size, in bytes, of Buffer.
  @param[in]   FormatString  Null-terminated ASCII format string.
  @param[in]   ...           Variable argument list for FormatString.

  @retval EFI_SUCCESS           The complete string was written to Buffer.
  @retval EFI_BUFFER_TOO_SMALL  The formatted string does not fit in Buffer.

**/
STATIC
EFI_STATUS
CmmFormat (
  OUT CHAR8        *Buffer,
  IN  UINTN        BufferSize,
  IN  CONST CHAR8  *FormatString,
  ...
  )
{
  VA_LIST  Marker;
  VA_LIST  MarkerCopy;
  UINTN    Length;

  VA_START (Marker, FormatString);                              // Marker -> first "..." arg
  VA_COPY (MarkerCopy, Marker);                                 // Independent copy
  Length = SPrintLengthAsciiFormat (FormatString, MarkerCopy);  // Pass 1: consumes the copy
  VA_END (MarkerCopy);

  if (Length >= BufferSize) {
    VA_END (Marker);
    return EFI_BUFFER_TOO_SMALL;
  }

  AsciiVSPrint (Buffer, BufferSize, FormatString, Marker);      // Pass 2: original is still at the start
  VA_END (Marker);

  return EFI_SUCCESS;
}

/**
  Insert a path translation entry into the CMM script.

  Writes the global variable declarations and y.spath.translate command
  for the given package into the DDR script buffer. Skips if the entry
  is already present (deduplication via CmmScriptContainsStr).

  @param[in]  PkgName       Package name.
  @param[in]  PkgRootPath   Package root path (workspace root).
  @param[in]  BuildOutPath  Build output path (relative to workspace root).

  @retval EFI_SUCCESS           The entry was appended, or is already present.
  @retval EFI_BUFFER_TOO_SMALL  The translation block does not fit in the
                                command scratch buffer.
  @retval EFI_OUT_OF_RESOURCES  The script buffer is full.

**/
STATIC
EFI_STATUS
InsertTranslationEntry (
  IN CHAR8  *PkgName,
  IN CHAR8  *PkgRootPath,
  IN CHAR8  *BuildOutPath
  )
{
  EFI_STATUS  Status;
  CHAR8       *TempCmdString;

  TempCmdString = (CHAR8 *)DDR_PTR (SCRATCH_CMD_OFFSET);

  // Check if this package translation is already in the script
  Status = CmmFormat (
             TempCmdString,
             SCRATCH_CMD_SIZE,
             CMM_TRANSLATE_FMT,
             PkgRootPath,
             PkgName
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (CmmScriptContainsStr (TempCmdString, AsciiStrLen (TempCmdString))) {
    return EFI_SUCCESS;
  }

  // Write the full translation block
  Status = CmmFormat (
             TempCmdString,
             SCRATCH_CMD_SIZE,
             CMM_TRANSLATE_BLOCK_FMT,
             PkgName,
             PkgName,
             PkgName,
             PkgName,
             PkgRootPath,
             PkgName,
             PkgName,
             PkgName,
             PkgName,
             PkgName,
             BuildOutPath
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = CmmAppend (TempCmdString, AsciiStrLen (TempCmdString));
  return Status;
}

/**
  Get the path separator character used in a path string.

  @param[in]  ImageSymbolFilePath  Path string to analyze.

  @retval '/'   Forward slash path separator found.
  @retval '\\'  Backslash path separator found.
  @retval 0     No path separator found or input is invalid.

**/
STATIC
CHAR8
GetPathSeparator (
  IN CHAR8  *ImageSymbolFilePath
  )
{
  CHAR8  *Ptr;

  if (ImageSymbolFilePath == NULL) {
    return 0;
  }

  for (Ptr = ImageSymbolFilePath; *Ptr != '\0'; Ptr++) {
    if ((*Ptr == '/') || (*Ptr == '\\')) {
      return *Ptr;
    }
  }

  return 0;
}

/**
  Convert ASCII string to lowercase in place.

  Converts all uppercase ASCII characters in the null-terminated string
  pointed to by SrcStr to their lowercase equivalents.

  @param[in, out]  SrcStr  Null-terminated source string to convert.

  @return  Pointer to the converted string (same as SrcStr).

**/
STATIC
CHAR8 *
AsciiToLower (
  IN OUT CHAR8  *SrcStr
  )
{
  CHAR8  Char;
  CHAR8  *TempPtr;

  TempPtr = SrcStr;

  while (*TempPtr != '\0') {
    Char = *TempPtr;
    if ((Char >= 'A') && (Char <= 'Z')) {
      Char    += ('a' - 'A');
      *TempPtr = Char;
    }

    TempPtr++;
  }

  return SrcStr;
}

/**
  Get parent directory name that doesn't contain "obj".

  Scans backwards through the path from DirectoryPtr, skipping any
  directory component whose name contains "obj", and returns the first
  component that does not.

  @param[in]   FullPathPtr           Full path string. Must not be NULL.
  @param[in]   DirectoryPtr          Pointer to current directory position
                                     within FullPathPtr. Must not be NULL and
                                     must be greater than FullPathPtr.
  @param[out]  DirectoryNameSizePtr  Pointer to store directory name size.

  @return  Pointer to directory name within FullPathPtr, or NULL if not found.

**/
STATIC
CHAR8 *
GetNoObjParentDirectory (
  IN  CHAR8  *FullPathPtr,
  IN  CHAR8  *DirectoryPtr,
  OUT UINTN  *DirectoryNameSizePtr
  )
{
  CHAR8  TempDirectoryName[128];
  CHAR8  *Ptr;
  CHAR8  *SegmentEnd;
  UINTN  Size;

  if ((FullPathPtr == NULL) || (DirectoryPtr == NULL) || (DirectoryPtr <= FullPathPtr)) {
    return NULL;
  }

  SegmentEnd = DirectoryPtr;
  Ptr        = DirectoryPtr - 1;

  while (Ptr > FullPathPtr) {
    if ((*Ptr == '/') || (*Ptr == '\\')) {
      Size = (UINTN)(SegmentEnd - Ptr) - 1;

      if ((Size > 0) && (Size < sizeof (TempDirectoryName))) {
        AsciiStrnCpyS (TempDirectoryName, sizeof (TempDirectoryName), Ptr + 1, Size);
        AsciiToLower (TempDirectoryName);

        if (AsciiStrStr (TempDirectoryName, "obj") == NULL) {
          if (DirectoryNameSizePtr != NULL) {
            *DirectoryNameSizePtr = Size;
          }

          return Ptr + 1;
        }
      }

      SegmentEnd = Ptr;
    }

    Ptr--;
  }

  return NULL;
}

/**
  Extract package name and symbol path from image path, and register
  the path translation entry in the CMM script.

  Parses a PDB/ELF symbol file path of the form:
    <WorkspaceRoot>/Build/<PkgName>/<Config>_<Toolchain>/AARCH64/<SymbolPath>
  and returns the package name and the symbol file path relative to the
  architecture directory.

  @param[in]   ImageSymbolFilePath  Full path to symbol file.
  @param[out]  PkgName              Receives the package name in the DDR
                                    scratch buffer. Set only on success.
  @param[out]  SymFilePath          Receives the symbol file path within the
                                    architecture directory. Set only on success.

  @retval EFI_SUCCESS            The path was parsed and the translation entry
                                 is present in the script.
  @retval EFI_INVALID_PARAMETER  ImageSymbolFilePath, PkgName, or SymFilePath
                                 is NULL.
  @retval EFI_UNSUPPORTED        The path contains no path separator.
  @retval EFI_NOT_FOUND          The path does not follow the expected
                                 Build/<PkgName>/<Config>_<Toolchain>/AARCH64
                                 layout.
  @retval EFI_BUFFER_TOO_SMALL   The path, the package name, or the translation
                                 entry does not fit in its scratch buffer.
  @retval EFI_OUT_OF_RESOURCES   The script buffer is full.

**/
STATIC
EFI_STATUS
GetPkgNameAndSymbolPath (
  IN  CHAR8  *ImageSymbolFilePath,
  OUT CHAR8  **PkgName,
  OUT CHAR8  **SymFilePath
  )
{
  EFI_STATUS  Status;
  CHAR8       *PathSep;
  CHAR8       *WorkPath;
  CHAR8       *PkgNameBuf;
  CHAR8       *BuildPtr;
  CHAR8       *ConfigPtr;
  CHAR8       *ArchPtr;
  CHAR8       *SymbolPath;
  CHAR8       *PkgNameStart;
  CHAR8       *FallbackPtr;
  CHAR8       Pattern[32];
  CHAR8       Sep;
  UINTN       PatternLen;
  UINTN       PkgNameLen;
  UINTN       Index;
  UINTN       FallbackSize;

  if ((ImageSymbolFilePath == NULL) || (PkgName == NULL) || (SymFilePath == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  // Determine path separator once - use string literal pointer (not stack array)
  Sep = GetPathSeparator (ImageSymbolFilePath);
  if (Sep == '/') {
    PathSep = "/";
  } else if (Sep == '\\') {
    PathSep = "\\";
  } else {
    return EFI_UNSUPPORTED;
  }

  WorkPath   = (CHAR8 *)DDR_PTR (SCRATCH_PATH_OFFSET);
  PkgNameBuf = (CHAR8 *)DDR_PTR (SCRATCH_PKG_OFFSET);

  // Copy path into scratch buffer for in-place modification
  Status = AsciiStrCpyS (WorkPath, SCRATCH_PATH_SIZE, ImageSymbolFilePath);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // Locate /Build/ directory
  AsciiSPrint (Pattern, sizeof (Pattern), "%aBuild%a", PathSep, PathSep);
  BuildPtr = AsciiStrStr (WorkPath, Pattern);
  if (BuildPtr == NULL) {
    return EFI_NOT_FOUND;
  }

  // Locate /DEBUG_ or /RELEASE_ configuration directory
  AsciiSPrint (Pattern, sizeof (Pattern), "%aDEBUG_", PathSep);
  ConfigPtr = AsciiStrStr (WorkPath, Pattern);
  if (ConfigPtr == NULL) {
    AsciiSPrint (Pattern, sizeof (Pattern), "%aRELEASE_", PathSep);
    ConfigPtr = AsciiStrStr (WorkPath, Pattern);
    if (ConfigPtr == NULL) {
      return EFI_NOT_FOUND;
    }
  }

  // Locate /AARCH64/ architecture directory; PatternLen used to skip past it
  PatternLen = AsciiSPrint (Pattern, sizeof (Pattern), "%aAARCH64%a", PathSep, PathSep);
  ArchPtr    = AsciiStrStr (WorkPath, Pattern);
  if (ArchPtr == NULL) {
    return EFI_NOT_FOUND;
  }

  // Symbol file path starts immediately after /AARCH64/
  SymbolPath = ArchPtr + PatternLen;
  // PkgName starts after /Build (skip separator + "Build", point to trailing sep)
  PkgNameStart = BuildPtr + AsciiStrLen ("/Build");

  if (ConfigPtr <= PkgNameStart) {
    return EFI_NOT_FOUND;
  }

  PkgNameLen = (UINTN)(ConfigPtr - PkgNameStart);
  if (PkgNameLen >= SCRATCH_PKG_SIZE) {
    return EFI_BUFFER_TOO_SMALL;
  }

  if (PkgNameLen == 0) {
    // No explicit package directory - fall back to the nearest non-obj parent
    FallbackSize = 0;
    FallbackPtr  = GetNoObjParentDirectory (WorkPath, BuildPtr, &FallbackSize);
    if ((FallbackPtr == NULL) || (FallbackSize == 0)) {
      return EFI_NOT_FOUND;
    }

    if (FallbackSize >= SCRATCH_PKG_SIZE) {
      return EFI_BUFFER_TOO_SMALL;
    }

    PkgNameStart             = FallbackPtr;
    PkgNameLen               = FallbackSize;
    PkgNameStart[PkgNameLen] = 0;
  } else {
    PkgNameStart++;
    PkgNameLen--;
  }

  // Copy package name to DDR buffer, replacing path separators with '_'
  Status = AsciiStrnCpyS (PkgNameBuf, SCRATCH_PKG_SIZE, PkgNameStart, PkgNameLen);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  for (Index = 0; Index < PkgNameLen; Index++) {
    if ((PkgNameBuf[Index] == '/') || (PkgNameBuf[Index] == '\\')) {
      PkgNameBuf[Index] = '_';
    }
  }

  // Split WorkPath at the Build directory to isolate the workspace root
  *BuildPtr = 0;
  BuildPtr++;

  // Remove the trailing separator before the symbol file path.
  // SymbolPath must be > WorkPath; if not, the path is malformed.
  if (SymbolPath <= WorkPath) {
    return EFI_NOT_FOUND;
  }

  *(SymbolPath - 1) = 0;

  // Register the path translation entry in the CMM script
  Status = InsertTranslationEntry (PkgNameBuf, WorkPath, BuildPtr);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  *PkgName     = PkgNameBuf;
  *SymFilePath = SymbolPath;

  return EFI_SUCCESS;
}

/**
  Format the symbol load address of an image for a data.load.elf command.

  For a PE image, the load address is the image address. For a TE image, the
  image address is the TE header, and the symbols must be loaded at the TE
  header minus the TE stripped offset (StrippedSize - sizeof (EFI_TE_IMAGE_HEADER)),
  matching the PE/COFF loader's TE address adjustment. The TE stripped offset
  is emitted as a TRACE32 expression suffix, so the address text still starts
  with the TE header address, which CalculateEntryPoint.cmm uses to parse the
  image header.

  @param[in]   ImageContext  Pointer to the image context structure.
  @param[out]  Buffer        Buffer that receives the null-terminated address text.
  @param[in]   BufferSize    Size, in bytes, of Buffer.

**/
STATIC
VOID
FormatLoadAddress (
  IN  PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext,
  OUT CHAR8                         *Buffer,
  IN  UINTN                         BufferSize
  )
{
  EFI_TE_IMAGE_HEADER   *TeHdr;
  EFI_PHYSICAL_ADDRESS  TeHeaderAddress;
  UINT32                TeStrippedOffset;

  TeHdr = (EFI_TE_IMAGE_HEADER *)(UINTN)ImageContext->ImageAddress;

  if ((ImageContext->IsTeImage) &&
      (ImageContext->ImageAddress != 0) &&
      (TeHdr->Signature == EFI_TE_IMAGE_HEADER_SIGNATURE) &&
      (TeHdr->StrippedSize > sizeof (EFI_TE_IMAGE_HEADER)))
  {
    TeHeaderAddress  = ImageContext->ImageAddress;
    TeStrippedOffset = (UINT32)(TeHdr->StrippedSize - sizeof (EFI_TE_IMAGE_HEADER));

    // "0x<TE header address>-0x<TE stripped offset>"
    AsciiSPrint (
      Buffer,
      BufferSize,
      "0x%016lx-0x%x",
      TeHeaderAddress,
      TeStrippedOffset
      );
    return;
  }

  // "0x<image address>"
  AsciiSPrint (Buffer, BufferSize, "0x%016lx", ImageContext->ImageAddress);
}

/**
  Append a load command that uses the absolute symbol file path.

  Used when the symbol path does not follow the Build layout.

  @param[in]  SymbolPath  Symbol file path of the image.
  @param[in]  LoadAddr    Load address string from FormatLoadAddress().

  @retval EFI_SUCCESS           The load command was appended.
  @retval EFI_BUFFER_TOO_SMALL  The command does not fit in the command
                                scratch buffer.
  @retval EFI_OUT_OF_RESOURCES  The script buffer is full.

**/
STATIC
EFI_STATUS
AppendAbsolutePathLoad (
  IN CONST CHAR8  *SymbolPath,
  IN CONST CHAR8  *LoadAddr
  )
{
  EFI_STATUS  Status;
  CHAR8       *CmdBuf;

  CmdBuf = (CHAR8 *)DDR_PTR (SCRATCH_CMD_OFFSET);

  Status = CmmFormat (
             CmdBuf,
             SCRATCH_CMD_SIZE,
             CMM_ABSOLUTE_LOAD_FMT,
             SymbolPath,
             LoadAddr
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = CmmAppend (CmdBuf, AsciiStrLen (CmdBuf));
  return Status;
}

/**
  Append a load command that uses the package-relative symbol file path.

  Skips the append if a load command for the same address is already in
  the script.

  @param[in]  PkgName      Package name from GetPkgNameAndSymbolPath().
  @param[in]  SymFilePath  Symbol file path relative to the package build
                           output directory.
  @param[in]  LoadAddr     Load address string from FormatLoadAddress().

  @retval EFI_SUCCESS           The load command was appended, or is already
                                present.
  @retval EFI_BUFFER_TOO_SMALL  The command does not fit in the command
                                scratch buffer.
  @retval EFI_OUT_OF_RESOURCES  The script buffer is full.

**/
STATIC
EFI_STATUS
AppendPackageLoad (
  IN CONST CHAR8  *PkgName,
  IN CONST CHAR8  *SymFilePath,
  IN CONST CHAR8  *LoadAddr
  )
{
  EFI_STATUS  Status;
  CHAR8       *CmdBuf;

  CmdBuf = (CHAR8 *)DDR_PTR (SCRATCH_CMD_OFFSET);

  // Dedup check: skip if this module is already in the script
  Status = CmmFormat (
             CmdBuf,
             SCRATCH_CMD_SIZE,
             CMM_LOAD_FMT,
             LoadAddr
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (CmmScriptContainsStr (CmdBuf, AsciiStrLen (CmdBuf))) {
    return EFI_SUCCESS;
  }

  Status = CmmFormat (
             CmdBuf,
             SCRATCH_CMD_SIZE,
             CMM_PACKAGE_LOAD_FMT,
             PkgName,
             SymFilePath,
             LoadAddr
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = CmmAppend (CmdBuf, AsciiStrLen (CmdBuf));
  return Status;
}

/**
  Stop in BreakPointFunction() if the image matches the stop-driver name.

  TRACE32 writes the stop-driver name into DDR before boot. Both strings
  are copied into scratch buffers and lowercased, so the comparison is
  case-insensitive and the originals in DDR are not modified.

  @param[in]  SymbolPath  Symbol file path of the image.

  @retval EFI_SUCCESS           No stop-driver name is set, or the check
                                was done.
  @retval EFI_BUFFER_TOO_SMALL  SymbolPath does not fit in the command
                                scratch buffer.

**/
STATIC
EFI_STATUS
BreakIfStopDriver (
  IN CONST CHAR8  *SymbolPath
  )
{
  EFI_STATUS  Status;
  CHAR8       *StopDriverName;
  CHAR8       *StopNameBuf;
  CHAR8       *PathBuf;

  StopDriverName = (CHAR8 *)DDR_PTR (STOP_DRIVER_OFFSET);
  if (StopDriverName[0] == 0) {
    return EFI_SUCCESS;
  }

  // Copy at most STOP_DRIVER_SIZE-1 chars to guarantee null termination even
  // if TRACE32 filled all 64 bytes of StopDriverName without a null terminator.
  StopNameBuf = (CHAR8 *)DDR_PTR (SCRATCH_PKG_OFFSET);
  Status      = AsciiStrnCpyS (StopNameBuf, SCRATCH_PKG_SIZE, StopDriverName, STOP_DRIVER_SIZE - 1);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  AsciiToLower (StopNameBuf);

  PathBuf = (CHAR8 *)DDR_PTR (SCRATCH_CMD_OFFSET);
  Status  = AsciiStrCpyS (PathBuf, SCRATCH_CMD_SIZE, SymbolPath);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  AsciiToLower (PathBuf);

  if (AsciiStrStr (PathBuf, StopNameBuf) != NULL) {
    BreakPointFunction ();
  }

  return EFI_SUCCESS;
}

/**
  Process image loading event and update the symbol loading debug script.

  @param[in]  ImageContext  Pointer to the image context structure that describes the
                            PE/COFF image that has already been loaded and relocated.

  @retval EFI_SUCCESS            The load command was appended, the image is
                                 already in the script, or the image has no
                                 debug symbol file path.
  @retval EFI_INVALID_PARAMETER  ImageContext is NULL.
  @retval EFI_BUFFER_TOO_SMALL   A path, package name, or command does not fit
                                 in its scratch buffer.
  @retval EFI_OUT_OF_RESOURCES   The script buffer is full.

**/
EFI_STATUS
ProcessImageLoad (
  IN PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  EFI_STATUS  Status;
  CHAR8       *ImagePathPtr;
  CHAR8       *PkgName;
  CHAR8       *SymFilePath;
  CHAR8       LoadAddr[LOAD_ADDRESS_STR_SIZE];

  if (ImageContext == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (ImageContext->PdbPointer == NULL) {
    DEBUG ((DEBUG_INFO, "TRACE32: No symbol path for image at 0x%lx\n", ImageContext->ImageAddress));
    return EFI_SUCCESS;
  }

  CmmInitIfNeeded ();

  // Clear package name scratch buffer (used as null-terminated string)
  ZeroMem (DDR_PTR (SCRATCH_PKG_OFFSET), SCRATCH_PKG_SIZE);

  ImagePathPtr = ImageContext->PdbPointer;
  PkgName      = NULL;
  SymFilePath  = NULL;

  FormatLoadAddress (ImageContext, LoadAddr, sizeof (LoadAddr));

  Status = GetPkgNameAndSymbolPath (ImagePathPtr, &PkgName, &SymFilePath);
  if ((Status == EFI_NOT_FOUND) || (Status == EFI_UNSUPPORTED)) {
    // Path does not follow the Build layout - load by absolute path
    Status = AppendAbsolutePathLoad (ImagePathPtr, LoadAddr);
  } else if (!EFI_ERROR (Status)) {
    Status = AppendPackageLoad (PkgName, SymFilePath, LoadAddr);
  }

  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = BreakIfStopDriver (ImagePathPtr);
  return Status;
}

/**
  Process image unload event.

  This implementation uses an append-only model and does not remove entries.

  @param[in]  ImageContext  Pointer to the image context structure.

**/
VOID
ProcessImageUnload (
  IN PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  //
  // Append-only model: do not remove entries on unload.
  //
  return;
}

/**
  Performs additional actions after a PE/COFF image has been loaded and relocated.

  Failures are logged here because the PeCoffExtraActionLib interface does
  not return a status.

  @param[in]  ImageContext  Pointer to the image context structure that describes the
                            PE/COFF image that has already been loaded and relocated.

**/
VOID
EFIAPI
PeCoffLoaderRelocateImageExtraAction (
  IN PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  EFI_STATUS  Status;

  if (ImageContext == NULL) {
    DEBUG ((DEBUG_ERROR, "TRACE32: %a: ImageContext is NULL\n", __func__));
    return;
  }

  Status = ProcessImageLoad (ImageContext);
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_WARN,
      "TRACE32: Failed to add symbols for image at 0x%lx (%a): %r\n",
      ImageContext->ImageAddress,
      (ImageContext->PdbPointer != NULL) ? ImageContext->PdbPointer : "no symbol path",
      Status
      ));
  }
}

/**
  Performs additional actions just before a PE/COFF image is unloaded.  Any resources
  that were allocated by PeCoffLoaderRelocateImageExtraAction() must be freed.

  @param[in, out]  ImageContext  Pointer to the image context structure that describes the
                                 PE/COFF image that is being unloaded.

**/
VOID
EFIAPI
PeCoffLoaderUnloadImageExtraAction (
  IN OUT PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  if (ImageContext == NULL) {
    DEBUG ((DEBUG_ERROR, "TRACE32: %a: ImageContext is NULL\n", __func__));
    return;
  }

  if (ImageContext->ImageSize == 0) {
    DEBUG ((DEBUG_ERROR, "TRACE32: %a: ImageSize is zero\n", __func__));
    return;
  }

  ProcessImageUnload (ImageContext);
}
