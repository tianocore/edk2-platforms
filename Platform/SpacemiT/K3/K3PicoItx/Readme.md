Support for the SpacemiT K3 Pico-ITX board is available in this directory.
The firmware boots to the UEFI Shell on the serial console.

# How to build (Linux Environment)

## Prerequisites

The build requires Python 3, acpica-tools, libuuid, a RISC-V GCC
cross-compiler, `mkimage` and `fastboot`. On Ubuntu:

```
$ sudo apt-get install build-essential uuid-dev acpica-tools python3 git \
    gcc-riscv64-linux-gnu u-boot-tools fastboot
```

## Obtaining source code

```
$ export WORKSPACE=/work/git/tianocore
$ mkdir -p $WORKSPACE && cd $WORKSPACE
$ git clone https://github.com/tianocore/edk2.git
$ cd edk2 && git submodule update --init && cd $WORKSPACE
$ git clone https://github.com/tianocore/edk2-platforms.git
$ cd edk2-platforms && git submodule update --init && cd $WORKSPACE
$ export PACKAGES_PATH=$PWD/edk2:$PWD/edk2-platforms
```

## Manual building

```
$ export GCC_RISCV64_PREFIX=riscv64-linux-gnu-
$ . edk2/edksetup.sh
$ make -C edk2/BaseTools
$ build -b RELEASE -a RISCV64 -t GCC -p Platform/SpacemiT/K3/K3PicoItx/K3PicoItx.dsc
```

Build output: `$WORKSPACE/Build/K3PicoItx/RELEASE_GCC/FV/K3_PICO_ITX.fd`

## FIT image generation

The SpacemiT first-stage bootloader (`FSBL.bin`) loads a FIT image that
contains OpenSBI, EDK II and the board DTB. Put the following files in one
directory:

- `K3_PICO_ITX.fd` from the build above.
- `fw_dynamic.bin` built from
  [SpacemiT OpenSBI](https://github.com/spacemit-com/opensbi-upstream) with
  `make CROSS_COMPILE=riscv64-linux-gnu- PLATFORM=generic`.
- `FSBL.bin` and `k3-pico-itx.dtb` from a SpacemiT K3 firmware release, for
  example [K3-Ubuntu-Images](https://github.com/spacemit-com/K3-Ubuntu-Images).

Save the following as `k3-pico-itx.its`:

```
/dts-v1/;

/ {
    description = "EDK2 FIT image for SpacemiT K3 Pico-ITX";
    #address-cells = <2>;

    images {
        uefi {
            description = "EDK2";
            type = "standalone";
            os = "u-boot";
            arch = "riscv";
            compression = "none";
            load = <0x1 0x02000000>;
            data = /incbin/("./K3_PICO_ITX.fd");
        };

        opensbi {
            description = "OpenSBI fw_dynamic Firmware";
            type = "firmware";
            os = "opensbi";
            arch = "riscv";
            compression = "none";
            load = <0x1 0x0>;
            entry = <0x1 0x0>;
            data = /incbin/("./fw_dynamic.bin");
        };

        fdt_pico_itx {
            description = "k3-pico-itx";
            type = "flat_dt";
            compression = "none";
            data = /incbin/("./k3-pico-itx.dtb");
        };
    };

    configurations {
        default = "conf_pico_itx";
        conf_pico_itx {
            description = "k3-pico-itx";
            firmware = "opensbi";
            loadables = "uefi";
            fdt = "fdt_pico_itx";
        };
    };
};
```

Then generate the image:

```
$ mkimage -f k3-pico-itx.its k3-pico-itx.itb
```

# How to boot K3 Pico-ITX (Linux Environment)

The following steps load the firmware into RAM over USB without modifying
on-board storage.

1. Connect the UART header (115200 8N1) and the USB DRD/OTG Type-C port to
   the host.
2. Hold the `FDL` button, then press and release the `RST` button to enter
   USB download mode.
3. Load the images:
   ```
   $ fastboot stage FSBL.bin && fastboot continue
   $ sleep 10
   $ fastboot stage k3-pico-itx.itb && fastboot continue
   ```

The serial console then enters the UEFI Shell.

# Known Issues and Limitations

UEFI variables are kept in RAM and are not preserved across reboots.
Storage, PCIe, USB, network and display drivers are not included, so the
firmware cannot boot an operating system.
