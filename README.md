<img src="images/icon.svg" width="128" height="128" alt="ProcessorReadings icon">

# ProcessorReadings

A macOS driver for the ASUS ZenBook Pro Duo 15 OLED UX582LR. It gives programs the processor values that Intel Power Gadget used to read.

> [!WARNING]
> It is made for this laptop and has not been tried on another model.

| Property | Use |
|---|---|
| `GraphicsMHz` | Read only. The clock of the Intel graphics unit, 0 while it sleeps. |
| `ProcessorRegisters` | Read only. The registers behind the temperatures, limits, and requested clocks. |

Ask for them by name. They are not in the list `ioreg` prints.

Intel Power Gadget has a driver of its own, which lets any program read and write the processor's registers and map all physical memory. Intel ended the tool and recommends removing it ([INTEL-SA-01037](https://www.intel.com/content/www/us/en/security-center/advisory/intel-sa-01037.html)). This driver only reads a fixed list of registers. [PowerGadget](https://github.com/magnaprog/PowerGadget) turns them into watts, clocks, and temperatures.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="images/readings-dark.svg">
  <img alt="ProcessorReadings reads the processor's temperatures, limits, and requested clocks. PowerGadget combines them with the energy and cycles from the macOS kernel, and gives the results to iStat Menus and PowerLog." src="images/readings.svg">
</picture>

## Registers

`ProcessorRegisters` holds 139 numbers of 64 bits. Each reading interrupts all threads for about a quarter of a millisecond, or for up to 5 ms if the cores have to wake first. Programs that ask within 10 ms get the same reading.

| Number | Register | What it holds |
|---|---|---|
| 0 | `0x1A2` | Highest temperature (bits 23:16), and how far below it the processor slows down (29:24) |
| 1 | `0x1B1` | Temperature of the package, counted down from the highest (22:16), and whether it is slowing down now (0) |
| 2 | `0x1B2` | Temperatures at which the package raises an interrupt |
| 3 | `0x614` | Design power |
| 4 | `0x610` | Power limits |
| 5 | `0x64D` | Energy of the whole laptop, on models that measure it |
| 6 | `MCHBAR 0x59A0` | Power limits again. The processor follows the lower ones. |
| 7 | `MCHBAR 0x5998` | Highest graphics clock (7:0), in steps of 50 MHz |
| 8 | `MCHBAR 0x5948` | Graphics clock now (25:17), in steps of 16.67 MHz. This is `GraphicsMHz`. |
| 9 | Graphics `0xA008` | Graphics clock macOS asked for (31:23), in the same steps. 0 while the unit sleeps. |
| 10 | | Which register the clock requests below are from: `0x774` if the processor picks its clock itself, else `0x199` |
| 11 + 2 n | `0x19C` | Temperature of thread n, like number 1. Both threads of a core share a sensor. |
| 12 + 2 n | see 10 | Clock macOS asked for on thread n |

Intel's [manual](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html) (volume 4) and [datasheet](https://cdrdv2-public.intel.com/615212/615212-003.pdf) (volume 2) describe them. macOS itself gives programs the energy counters and the cycles of each thread.

iStat Menus 6 looks for Intel's driver class before it asks for the clocks, so the driver has an empty class with that name. Intel's own driver cannot load beside it.

## Install

The driver is part of the [UX582 EFI](https://github.com/magnaprog/ASUS-ZenBook-Pro-Duo-15-OLED-UX582-Hackintosh). To use it in another EFI for this laptop, put `ProcessorReadings.kext` into `EFI/OC/Kexts` and add it to `Kernel > Add` in `config.plist`, after AsusSMC, with `MinKernel` 22.0.0 and `MaxKernel` 25.99.99.

Tested on macOS Tahoe 26.7.5 with BIOS 305. On Ventura only an earlier version was tried. macOS 14 and 15 are untested.

## Build

Get [MacKernelSDK](https://github.com/acidanthera/MacKernelSDK) and Apple's command line tools, then run:

```sh
SDK=/path/to/MacKernelSDK bash build.sh
```

## License and disclaimer

Copyright (c) 2026 Kevin Lee.

[GNU GPL v3](LICENSE), without any warranty. You use it at your own risk. This is an independent project, which ASUS, Intel, and Apple did not make or approve.
