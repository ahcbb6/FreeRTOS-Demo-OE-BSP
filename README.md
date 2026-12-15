# FreeRTOS-Demo-OE-BSP

Reusable FreeRTOS board support for OpenEmbedded's QEMU machines:

| Machine | CPU | Execution mode | Upstream kernel port |
| --- | --- | --- | --- |
| `qemuarm` | Cortex-A15 | AArch32, privileged modes | `ARM_CA9` |
| `qemuarm64` | Cortex-A57 | AArch64, EL1 | `ARM_AARCH64` |
| `qemuriscv32` | RV32GC | RISC-V 32-bit, machine mode | `RISC-V` |
| `qemuriscv64` | RV64GC | RISC-V 64-bit, machine mode | `RISC-V` |
| `qemux86` | IvyBridge on Q35 | IA32, protected mode | `IA32_flat` |

All use one core. The two ARM targets share GICv2, the architectural physical
timer, a PL011 console, and memory layout. RISC-V uses a 16550-compatible UART
and CLINT machine timer. x86 uses COM1 port I/O and a calibrated local APIC
timer. Console formatting, idle handling, and fatal
diagnostics are common to all targets.

## Code organization

- [platform.c](platform.c) and [platform.h](platform.h): common console
  formatting, idle handling, and fatal diagnostics.
- [platform-arm.c](platform-arm.c): PL011, GICv2, and ARM tick scheduling.
- [platform-riscv.c](platform-riscv.c): 16550 UART and unexpected trap handling.
- [platform-x86.c](platform-x86.c): COM1, exception gate setup, legacy PIC
  masking, and PIT-based APIC timer calibration.
- [FreeRTOSBSPConfig.h](FreeRTOSBSPConfig.h): hardware-specific FreeRTOS
  configuration, tick hooks, and assertion handling.
- [linker.ld](linker.ld): memory layout and bootstrap/IRQ stacks.
- [arch/arm](arch/arm) and [arch/aarch64](arch/aarch64): startup, exception
  vectors, and architectural timer/register access.
- [arch/riscv](arch/riscv): shared RV32/RV64 machine-mode startup, interrupt
  masking, and memory layout; startup selects word width using `__riscv_xlen`.
- [arch/ia32](arch/ia32): Multiboot header, flat GDT, startup, fatal exception
  stubs, interrupt masking, and memory layout.
- [freertos-bsp.mk](freertos-bsp.mk): reusable application/kernel/BSP build
  rules, selecting the upstream kernel port through `ARCH`.

No application tasks or FreeRTOS kernel sources are bundled here.

## Building with Yocto

The [meta-freertos](https://github.com/ahcbb6/meta-freertos) layer's
`freertos-qemubsp` class fetches this BSP separately from the application and
inherits `freertos-image` to fetch
[FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel). It supplies
Yocto's target compiler, source paths, common flags, and single-core ELF boot
defaults. `freertos-qemuvirt` adds ARM/RISC-V settings and ARM kernel
compatibility patches; `freertos-qemux86` adds Q35/IvyBridge, COM1, and
non-KVM runtime-test settings. The demo recipe selects the appropriate class.

For the [demo application](https://github.com/ahcbb6/FreeRTOS-Demo-OE), select
`DISTRO = "freertos"` and `MACHINE = "qemuarm"`, `"qemuarm64"`,
`"qemuriscv32"`, `"qemuriscv64"`, or `"qemux86"`, then run:

```sh
bitbake freertos-demo
runqemu nographic
```

## RISC-V details

Both RV32 and RV64 boot directly in machine mode with `-bios none`, without
OpenSBI or U-Boot. They share the memory layout with RAM at `0x80000000`.
Yocto retains the RV32GC/ILP32D and RV64GC/LP64D compiler tunes. RV32 uses
`medlow`; for RV64 the distro builds both the application and target runtime
libraries with `medany` to address this RAM location.
Startup initializes `gp`, the boot stack, BSS, FPU state, and `mtvec`.

The upstream `RISC-V` port supplies task context switching and the timer
interrupt handler, using its `RISCV_MTIME_CLINT_no_extensions` header.
`mtime` is at `0x0200bff8`, `mtimecmp` at `0x02004000`, and the QEMU timer
frequency is 10 MHz. The port's floating-point context support is enabled
consistently for both C and assembly. Vectors are not enabled in the compiler
tune or saved by this BSP.

UART access is polled, so no PLIC driver is needed for this demo. Unexpected
exceptions and external interrupts produce fatal diagnostics rather than
silently looping.

## x86 details

The 32-bit `qemux86` target boots a Multiboot ELF linked at `0x00100000`.
GNU assembly startup installs a flat GDT, initializes segment registers and
the boot stack, clears BSS, and initializes the platform before calling
`main`. No NASM dependency or bootable disk image is needed.

The BSP masks the legacy PICs, initializes polled COM1 at port `0x3f8`, and
installs fatal exception gates in the upstream port's IDT. The `IA32_flat`
port provides task context switching, yields, interrupt priorities, and the
local APIC timer interrupt. The BSP measures the APIC timer clock against PIT
channel 2 rather than assuming it equals the CPU clock. Idle uses `hlt`.

This configuration saves integer task contexts only. The FreeRTOS distro
disables SSE, MMX, and hardware floating-point code generation for both the
application and target runtime libraries and selects the port-compatible
four-byte stack calling convention. Floating-point task support, SMP, and
native x86-64 execution are not enabled. Runtime tests use QEMU software
emulation and check both two- and ten-second task intervals.

## Reusing the BSP

An application supplies `main`, its task/hooks implementation, and a
`FreeRTOSConfig.h` that includes `FreeRTOSBSPConfig.h`. Its Makefile lists
application objects and includes this repository's build rules:

```make
APP_OBJECTS = main.o
include $(BSP_SRC)/freertos-bsp.mk
```

Its Yocto recipe inherits `freertos-qemuvirt` for ARM/RISC-V or
`freertos-qemux86` for x86, fetches the app as the named
source `app` with `SRCREV_app`, and sets `S`/`B` to the application directory
and `BAREMETAL_BINNAME = "image"`. The class passes `BSP_SRC`, `FREERTOS_SRC`,
`ARCH`, `CC`, `OBJCOPY`, and target flags. Build outputs are `image.elf` and
`image.bin`; compilation does not modify the BSP or kernel source trees.

The build rules use `heap_4` and the kernel's tasks, queues, and lists.
Applications enabling additional kernel services must add their required
objects to `APP_OBJECTS`. Use separate application build trees for each
architecture, as Yocto does, or run `make clean` before switching.

## License
MIT; see [LICENSE](LICENSE). FreeRTOS-Kernel has its own license.
