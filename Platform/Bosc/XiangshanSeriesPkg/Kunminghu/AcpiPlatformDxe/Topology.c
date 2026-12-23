/** @file
  Device tree topology discovery for the Kunminghu ACPI driver.

  Copyright (c) 2026, hengyijiyuan. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "AcpiPlatformDxe.h"

#define RISCV_IRQ_S_EXT  9U
#define RISCV_IRQ_M_EXT  11U

STATIC
UINT32
FdtReadU32 (
  IN CONST VOID  *Data
  )
{
  UINT32  Value;

  CopyMem (&Value, Data, sizeof (Value));
  return SwapBytes32 (Value);
}

STATIC
UINT64
FdtReadU64 (
  IN CONST VOID  *Data
  )
{
  UINT64  Value;

  CopyMem (&Value, Data, sizeof (Value));
  return SwapBytes64 (Value);
}

/**
  Read one 2-address-cell / 2-size-cell "reg" entry.
**/
STATIC
EFI_STATUS
FdtReadReg64 (
  IN  CONST VOID  *Reg,
  IN  UINT32      RegSize,
  IN  UINTN       Index,
  OUT UINT64      *Base,
  OUT UINT64      *Size
  )
{
  CONST UINT8  *P;

  if ((Index + 1) * 16 > RegSize) {
    return EFI_NOT_FOUND;
  }

  P     = (CONST UINT8 *)Reg + Index * 16;
  *Base = (FdtReadU64 (P));
  *Size = (FdtReadU64 (P + 8));
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
FdtGetU32 (
  IN  FDT_CLIENT_PROTOCOL  *FdtClient,
  IN  INT32                Node,
  IN  CONST CHAR8          *Name,
  OUT UINT32               *Value
  )
{
  EFI_STATUS   Status;
  CONST VOID   *Prop;
  UINT32       PropSize;

  Status = FdtClient->GetNodeProperty (FdtClient, Node, Name, &Prop, &PropSize);
  if (EFI_ERROR (Status) || (PropSize != sizeof (UINT32))) {
    return EFI_NOT_FOUND;
  }

  *Value = FdtReadU32 (Prop);
  return EFI_SUCCESS;
}

STATIC
BOOLEAN
IsaHasExtension (
  IN CONST CHAR8  *Isa,
  IN CONST CHAR8  *Ext
  )
{
  CONST CHAR8  *P;
  UINTN        ExtLen;

  if ((Isa == NULL) || (Ext == NULL)) {
    return FALSE;
  }

  ExtLen = AsciiStrLen (Ext);
  for (P = Isa; *P != '\0'; P++) {
    if ((*P == '_') && (AsciiStrnCmp (P + 1, Ext, ExtLen) == 0)) {
      CHAR8  Next = P[1 + ExtLen];
      if ((Next == '\0') || (Next == '_') || (Next == ',')) {
        return TRUE;
      }
    }
  }

  return FALSE;
}

STATIC
VOID
CopyFdtString (
  IN  CONST VOID  *Prop,
  IN  UINT32      PropSize,
  OUT CHAR8       *Buffer,
  IN  UINTN       BufferSize
  )
{
  UINTN  Len;

  Len = PropSize;
  if (Len >= BufferSize) {
    Len = BufferSize - 1;
  }

  CopyMem (Buffer, Prop, Len);
  Buffer[Len] = '\0';
}

/**
  Locate the S-mode IMSIC node ("riscv,imsics" whose external interrupt is
  IRQ_S_EXT) and read its geometry.
**/
STATIC
EFI_STATUS
DiscoverImsic (
  IN     FDT_CLIENT_PROTOCOL  *FdtClient,
  IN OUT KMH_TOPOLOGY         *Topo
  )
{
  EFI_STATUS   Status;
  INT32        Node;
  CONST VOID   *Prop;
  UINT32       PropSize;
  UINT64       Base;
  UINT64       Size;
  UINT32       Value;

  Topo->ImsicBase            = KMH_IMSIC_S_BASE;
  Topo->ImsicSize            = KMH_IMSIC_S_SIZE;
  Topo->ImsicNumIds          = KMH_IMSIC_NUM_IDS;
  Topo->ImsicGuestIndexBits  = KMH_IMSIC_GUEST_BITS;
  Topo->ImsicGroupIndexShift = KMH_IMSIC_GROUP_SHIFT;

  Status = FdtClient->FindCompatibleNode (FdtClient, "riscv,imsics", &Node);
  while (!EFI_ERROR (Status)) {
    UINT32  IrqType;

    IrqType = RISCV_IRQ_M_EXT;
    if (!EFI_ERROR (
           FdtClient->GetNodeProperty (
                        FdtClient,
                        Node,
                        "interrupts-extended",
                        &Prop,
                        &PropSize
                        )
           ) && (PropSize >= 8))
    {
      //
      // entries are [phandle][irq]; take the irq of the first entry.
      //
      IrqType = FdtReadU32 ((CONST UINT8 *)Prop + 4);
    }

    if (IrqType == RISCV_IRQ_S_EXT) {
      break;
    }

    Status = FdtClient->FindNextCompatibleNode (FdtClient, "riscv,imsics", Node, &Node);
  }

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_WARN, "%a: no S-mode IMSIC node, using defaults\n", __func__));
    return EFI_SUCCESS;
  }

  if (!EFI_ERROR (
         FdtClient->GetNodeProperty (FdtClient, Node, "reg", &Prop, &PropSize)
         ) &&
      !EFI_ERROR (FdtReadReg64 (Prop, PropSize, 0, &Base, &Size)))
  {
    Topo->ImsicBase = Base;
    Topo->ImsicSize = Size;
  }

  if (!EFI_ERROR (FdtGetU32 (FdtClient, Node, "riscv,num-ids", &Value))) {
    Topo->ImsicNumIds = Value;
  }

  if (!EFI_ERROR (FdtGetU32 (FdtClient, Node, "riscv,guest-index-bits", &Value))) {
    Topo->ImsicGuestIndexBits = Value;
  }

  if (!EFI_ERROR (FdtGetU32 (FdtClient, Node, "riscv,group-index-shift", &Value))) {
    Topo->ImsicGroupIndexShift = Value;
  }

  return EFI_SUCCESS;
}

/**
  Locate the S-mode APLIC node (the one without "riscv,children") and read
  its base address and source count.
**/
STATIC
EFI_STATUS
DiscoverAplic (
  IN     FDT_CLIENT_PROTOCOL  *FdtClient,
  IN OUT KMH_TOPOLOGY         *Topo
  )
{
  EFI_STATUS   Status;
  INT32        Node;
  CONST VOID   *Prop;
  UINT32       PropSize;
  UINT64       Base;
  UINT64       Size;
  UINT32       NumSources;
  BOOLEAN      Found;

  Topo->AplicBase        = KMH_APLIC_S_BASE;
  Topo->AplicSize        = KMH_APLIC_S_SIZE;
  Topo->AplicNumSources  = KMH_APLIC_NUM_SOURCES;
  Found                  = FALSE;

  Status = FdtClient->FindCompatibleNode (FdtClient, "riscv,aplic", &Node);
  while (!EFI_ERROR (Status)) {
    //
    // M-mode APLICs carry a "riscv,children" property pointing at the
    // delegated S-mode APLIC. Only the S-mode node is exposed to the OS.
    //
    if (EFI_ERROR (
          FdtClient->GetNodeProperty (
                       FdtClient,
                       Node,
                       "riscv,children",
                       &Prop,
                       &PropSize
                       )
          ))
    {
      if (!EFI_ERROR (
             FdtClient->GetNodeProperty (FdtClient, Node, "reg", &Prop, &PropSize)
             ) &&
          !EFI_ERROR (FdtReadReg64 (Prop, PropSize, 0, &Base, &Size)))
      {
        Topo->AplicBase = Base;
        Topo->AplicSize = Size;
        Found           = TRUE;

        NumSources = Topo->AplicNumSources;
        if (!EFI_ERROR (FdtGetU32 (FdtClient, Node, "riscv,num-sources", &NumSources))) {
          Topo->AplicNumSources = NumSources;
        }

        break;
      }
    }

    Status = FdtClient->FindNextCompatibleNode (FdtClient, "riscv,aplic", Node, &Node);
  }

  if (!Found) {
    DEBUG ((DEBUG_WARN, "%a: no S-mode APLIC node, using defaults\n", __func__));
  }

  return EFI_SUCCESS;
}

/**
  Read the UART MMIO window and interrupt. The Kunminghu device tree does not
  describe the UART interrupt, so fall back to the board model value.
**/
STATIC
EFI_STATUS
DiscoverUart (
  IN     FDT_CLIENT_PROTOCOL  *FdtClient,
  IN OUT KMH_TOPOLOGY         *Topo
  )
{
  EFI_STATUS   Status;
  INT32        Node;
  CONST VOID   *Prop;
  UINT32       PropSize;
  UINT64       Base;
  UINT64       Size;

  Topo->UartBase = KMH_UART_BASE;
  Topo->UartSize = KMH_UART_SIZE;
  Topo->UartGsi  = KMH_UART_GSI;

  Status = FdtClient->FindCompatibleNode (FdtClient, "ns16550a", &Node);
  if (EFI_ERROR (Status)) {
    Status = FdtClient->FindCompatibleNode (FdtClient, "snps,dw-apb-uart", &Node);
  }

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_WARN, "%a: no UART node, using defaults\n", __func__));
    return EFI_SUCCESS;
  }

  if (!EFI_ERROR (
         FdtClient->GetNodeProperty (FdtClient, Node, "reg", &Prop, &PropSize)
         ) &&
      !EFI_ERROR (FdtReadReg64 (Prop, PropSize, 0, &Base, &Size)))
  {
    Topo->UartBase = Base;
    Topo->UartSize = Size;
  }

  if (!EFI_ERROR (
         FdtClient->GetNodeProperty (FdtClient, Node, "interrupts", &Prop, &PropSize)
         ) && (PropSize >= 4))
  {
    Topo->UartGsi = FdtReadU32 (Prop);
  } else if (!EFI_ERROR (
                FdtClient->GetNodeProperty (
                             FdtClient,
                             Node,
                             "interrupts-extended",
                             &Prop,
                             &PropSize
                             )
                ) && (PropSize >= 8))
  {
    Topo->UartGsi = FdtReadU32 ((CONST UINT8 *)Prop + 4);
  }

  return EFI_SUCCESS;
}

/**
  Read the DRAM window from the /memory node.
**/
STATIC
EFI_STATUS
DiscoverDram (
  IN     FDT_CLIENT_PROTOCOL  *FdtClient,
  IN OUT KMH_TOPOLOGY         *Topo
  )
{
  EFI_STATUS   Status;
  INT32        Node;
  CONST VOID   *Reg;
  UINTN        AddressCells;
  UINTN        SizeCells;
  UINT32       RegSize;
  CONST UINT8  *P;
  UINT64       Base;
  UINT64       Size;
  UINTN        Index;

  Topo->DramBase = KMH_DRAM_BASE;
  Topo->DramSize = 0;

  Status = FdtClient->FindMemoryNodeReg (
                        FdtClient,
                        &Node,
                        &Reg,
                        &AddressCells,
                        &SizeCells,
                        &RegSize
                        );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_WARN, "%a: no memory node: %r\n", __func__, Status));
    return EFI_SUCCESS;
  }

  if ((RegSize < (AddressCells + SizeCells) * sizeof (UINT32)) ||
      (AddressCells > 2) || (SizeCells > 2) || (AddressCells == 0) || (SizeCells == 0))
  {
    DEBUG ((DEBUG_WARN, "%a: unsupported memory reg format\n", __func__));
    return EFI_SUCCESS;
  }

  P     = (CONST UINT8 *)Reg;
  Base  = 0;
  for (Index = 0; Index < AddressCells; Index++) {
    Base = (Base << 32) | FdtReadU32 (P);
    P   += sizeof (UINT32);
  }

  Size = 0;
  for (Index = 0; Index < SizeCells; Index++) {
    Size = (Size << 32) | FdtReadU32 (P);
    P   += sizeof (UINT32);
  }

  Topo->DramBase = Base;
  Topo->DramSize = Size;
  return EFI_SUCCESS;
}

/**
  Enumerate the virtio-mmio transports.
**/
STATIC
VOID
DiscoverVirtio (
  IN     FDT_CLIENT_PROTOCOL  *FdtClient,
  IN OUT KMH_TOPOLOGY         *Topo
  )
{
  EFI_STATUS   Status;
  INT32        Node;
  CONST VOID   *Prop;
  UINT32       PropSize;
  UINT64       Base;
  UINT64       Size;
  UINT32       Gsi;

  Status = FdtClient->FindCompatibleNode (FdtClient, "virtio,mmio", &Node);
  while (!EFI_ERROR (Status) && (Topo->NumVirtio < KMH_MAX_VIRTIO)) {
    Base = 0;
    Size = KMH_VIRTIO_SIZE;
    Gsi  = 0;

    if (!EFI_ERROR (
           FdtClient->GetNodeProperty (FdtClient, Node, "reg", &Prop, &PropSize)
           ))
    {
      FdtReadReg64 (Prop, PropSize, 0, &Base, &Size);
    }

    if (!EFI_ERROR (
           FdtClient->GetNodeProperty (
                        FdtClient,
                        Node,
                        "interrupts-extended",
                        &Prop,
                        &PropSize
                        )
           ) && (PropSize >= 8))
    {
      Gsi = FdtReadU32 ((CONST UINT8 *)Prop + 4);
    }

    if (Base != 0) {
      Topo->Virtio[Topo->NumVirtio].Base = Base;
      Topo->Virtio[Topo->NumVirtio].Size = Size;
      Topo->Virtio[Topo->NumVirtio].Gsi  = Gsi;
      Topo->NumVirtio++;
    }

    Status = FdtClient->FindNextCompatibleNode (FdtClient, "virtio,mmio", Node, &Node);
  }
}

/**
  Discover the platform topology from the device tree.
**/
EFI_STATUS
EFIAPI
KmhDiscoverTopology (
  OUT KMH_TOPOLOGY  *Topo
  )
{
  EFI_STATUS           Status;
  FDT_CLIENT_PROTOCOL  *FdtClient;
  INT32                Node;
  CONST VOID           *Prop;
  UINT32               PropSize;
  UINTN                HartIndex;
  BOOLEAN              FirstHart;

  ZeroMem (Topo, sizeof (*Topo));

  Topo->TimebaseFrequency = GetPerformanceCounterProperties (NULL, NULL);
  if (Topo->TimebaseFrequency == 0) {
    Topo->TimebaseFrequency = 1000000;
  }

  Topo->RomBase = KMH_ROM_BASE;
  Topo->RomSize = KMH_ROM_SIZE;
  Topo->MmuType = 0;

  Status = gBS->LocateProtocol (&gFdtClientProtocolGuid, NULL, (VOID **)&FdtClient);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: FDT_CLIENT_PROTOCOL not found: %r\n", __func__, Status));
    return Status;
  }

  //
  // Hart list, socket assignments and ISA capabilities.
  //
  HartIndex = 0;
  FirstHart = TRUE;
  Status    = FdtClient->FindCompatibleNode (FdtClient, "riscv", &Node);
  while (!EFI_ERROR (Status)) {
    UINT32  SocketId;
    UINT32  Value;

    if (HartIndex >= KMH_MAX_HARTS) {
      DEBUG ((DEBUG_ERROR, "%a: too many harts (max %u)\n", __func__, KMH_MAX_HARTS));
      return EFI_BUFFER_TOO_SMALL;
    }

    Topo->HartIds[HartIndex] = HartIndex;
    if (!EFI_ERROR (
           FdtClient->GetNodeProperty (FdtClient, Node, "reg", &Prop, &PropSize)
           ))
    {
      if (PropSize == sizeof (UINT32)) {
        Topo->HartIds[HartIndex] = FdtReadU32 (Prop);
      } else if (PropSize == sizeof (UINT64)) {
        Topo->HartIds[HartIndex] = FdtReadU64 (Prop);
      }
    }

    SocketId = 0;
    if (!EFI_ERROR (FdtGetU32 (FdtClient, Node, "numa-node-id", &Value))) {
      SocketId = Value;
    }

    if (SocketId >= KMH_MAX_SOCKETS) {
      SocketId = 0;
    }

    Topo->SocketId[HartIndex] = SocketId;
    Topo->HartsPerSocket[SocketId]++;
    Topo->LocalCpuId[HartIndex] = Topo->HartsPerSocket[SocketId] - 1;

    if (FirstHart) {
      if (!EFI_ERROR (
             FdtClient->GetNodeProperty (FdtClient, Node, "riscv,isa", &Prop, &PropSize)
             ))
      {
        CopyFdtString (Prop, PropSize, Topo->IsaString, sizeof (Topo->IsaString));
        Topo->HasZicbom = IsaHasExtension (Topo->IsaString, "zicbom");
        Topo->HasZicboz = IsaHasExtension (Topo->IsaString, "zicboz");
      }

      if (!EFI_ERROR (
             FdtClient->GetNodeProperty (FdtClient, Node, "riscv,cbom-block-size", &Prop, &PropSize)
             ) && (PropSize == sizeof (UINT32)))
      {
        Value = FdtReadU32 (Prop);
        Topo->CbomBlockSize = (Value > 0) ? (UINT32)HighBitSet32 (Value) : 0;
      }

      if (!EFI_ERROR (
             FdtClient->GetNodeProperty (FdtClient, Node, "riscv,cboz-block-size", &Prop, &PropSize)
             ) && (PropSize == sizeof (UINT32)))
      {
        Value = FdtReadU32 (Prop);
        Topo->CbozBlockSize = (Value > 0) ? (UINT32)HighBitSet32 (Value) : 0;
      }

      if (!EFI_ERROR (
             FdtClient->GetNodeProperty (FdtClient, Node, "mmu-type", &Prop, &PropSize)
             ))
      {
        if (AsciiStrnCmp ((CONST CHAR8 *)Prop, "riscv,sv57", 10) == 0) {
          Topo->MmuType = 2;
        } else if (AsciiStrnCmp ((CONST CHAR8 *)Prop, "riscv,sv48", 10) == 0) {
          Topo->MmuType = 1;
        } else {
          Topo->MmuType = 0;
        }
      }

      FirstHart = FALSE;
    }

    HartIndex++;
    Status = FdtClient->FindNextCompatibleNode (FdtClient, "riscv", Node, &Node);
  }

  Topo->NumHarts = (UINT32)HartIndex;
  if (Topo->NumHarts == 0) {
    DEBUG ((DEBUG_ERROR, "%a: no CPU nodes found in the FDT\n", __func__));
    return EFI_PROTOCOL_ERROR;
  }

  Topo->NumSockets = 1;

  Status = DiscoverImsic (FdtClient, Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = DiscoverAplic (FdtClient, Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = DiscoverUart (FdtClient, Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = DiscoverDram (FdtClient, Topo);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  DiscoverVirtio (FdtClient, Topo);

  DEBUG ((
    DEBUG_INFO,
    "%a: %u harts, ISA='%a', mmu=%u, timebase=%Lu Hz\n",
    __func__,
    Topo->NumHarts,
    Topo->IsaString,
    Topo->MmuType,
    Topo->TimebaseFrequency
    ));
  DEBUG ((
    DEBUG_INFO,
    "%a: IMSIC 0x%lx/0x%lx ids=%u guests=%u, APLIC 0x%lx/0x%lx sources=%u\n",
    __func__,
    Topo->ImsicBase,
    Topo->ImsicSize,
    Topo->ImsicNumIds,
    Topo->ImsicGuestIndexBits,
    Topo->AplicBase,
    Topo->AplicSize,
    Topo->AplicNumSources
    ));
  DEBUG ((
    DEBUG_INFO,
    "%a: UART 0x%lx/0x%lx gsi=%u, ROM 0x%lx/0x%lx, DRAM 0x%lx/0x%lx, %u virtio\n",
    __func__,
    Topo->UartBase,
    Topo->UartSize,
    Topo->UartGsi,
    Topo->RomBase,
    Topo->RomSize,
    Topo->DramBase,
    Topo->DramSize,
    Topo->NumVirtio
    ));

  return EFI_SUCCESS;
}