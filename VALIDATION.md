# Validation Record

Validation is layered so transport behavior is deterministic before hardware is connected.

## Static and Host Checks

The host harness supplies fake `Arduino.h` and `SPI.h` interfaces and exercises the production `.cpp` file. Covered behavior:

- SPI mode 0, MSB first, exactly 4 MHz
- exact 3-byte register read/write frames and CS boundaries
- explicit `0x25` acceptance and `0x24` distinction
- soft-reset polling, timeout, and status-clear order
- rejected reserved sample rate, photodiode bias, interrupt masks, sequence holes, excessive low-power rate, and infeasible timing
- exact configuration bytes, shutdown/start behavior, readback, simulated device clamp with fail-safe shutdown, and caller immutability
- overflow-before-count order, strict destination capacity, no premature FIFO pop, single burst, tags, and 19-bit values
- current conversion and atomic die-temperature read

Strict host command:

```powershell
$env:CXX = 'path\to\g++.exe'
powershell -ExecutionPolicy Bypass -File tests\run_host_tests.ps1
```

The production driver and test translation unit compiled with `-std=gnu++11 -Wall -Wextra -Werror`; the executable completed with `All MAX86141 host tests passed`. `tests/run_host_tests.ps1` discovers `CXX`, then `g++`, then `clang++`, puts the compiler's runtime directory on `PATH`, and builds in the system temporary directory. No test artifact is retained in the repository. These deterministic tests do not substitute for a real device test.

## Arduino / nRF52840 Build

The library's public API and dual-channel FIFO path were built in an isolated temporary PlatformIO project so no project-specific build configuration is shipped inside the Arduino library. Targets and toolchains:

- Board: Adafruit Feather nRF52840 Express
- Platform: `nordicnrf52 10.12.0`
- Framework package: `framework-arduinoadafruitnrf52 1.10700.0` (Arduino core 1.7.0)
- Toolchain: GCC Arm Embedded 7.2.1

| Target | Framework | Result | Artifact | SHA-256 |
| --- | --- | --- | ---: | --- |
| Adafruit Feather nRF52840 | `framework-arduinoadafruitnrf52 1.10700.0` (Arduino core 1.7.0) | success | `firmware.hex`, 164,135 B | `691718B9FBE1FE37292F175B378AD6E3A965C1373B003388A15026F47A64E592` |
| ESP32 Dev Module | `framework-arduinoespressif32 3.20017.0` | success | `firmware.bin`, 277,824 B | `F13ED55B291FACB6C0F3FF97D5499C9553CC275274005FFF776AEE298E1C94B9` |

The target harness compiles initialization, verified dual-channel configuration, LED-current conversion, and fixed-capacity FIFO reading. The final nRF52840 target build used 9,784 B RAM / 58,328 B flash. Both checked-in examples were also independently compiled for the nRF52840 target before the final fail-safe change; `RegisterProbe` used 8,760 B RAM / 55,400 B flash and `DualChannelBasic` used 9,784 B RAM / 58,800 B flash.

An additional direct Cortex-M4 compile of `MAX86141.cpp` completed with `-Wall -Wextra -Werror`, `-fno-exceptions`, and `-fno-rtti`. The firmware was built but not uploaded, because no MAX86141 target was connected.

## Independent Existing-Library Cross-Check

Compared after clean-room implementation against `MakerLabLPI/Max86141`:

| Behavior | Agreement / difference |
| --- | --- |
| Register transaction | Both use address, command, data |
| Command values | Both use write `0x00`, read `0xFF` |
| FIFO decode | Both use tag `(byte0 >> 3) & 0x1F` and value mask `0x7FFFF` |
| SPI mode | This library uses data-sheet mode 0; existing driver uses mode 3 |
| FIFO allocation | This library requires caller-owned fixed storage; existing driver allocates dynamically |
| Sequence packing | This library packs without modifying the caller; existing setter shifts caller elements in place |
| Part identity | This library enforces MAX86141 `0x25` and reports MAX86140 `0x24` separately |
| Configuration safety | This library validates reserved values/timing and performs readback |

This comparison is evidence of independent agreement on core framing and parsing, not proof of electrical operation.

## Required Hardware Acceptance Test

Before relying on acquired data:

1. Confirm 1.8 V rails, VLED, grounds, VREF, decoupling, and logic levels with a meter and oscilloscope.
2. Run `RegisterProbe`; require `PART_ID = 0x25`.
3. Capture SCLK/SDI/SDO/CSB with a logic analyzer; verify mode 0, <=4 MHz, 24 clocks per normal access, and one continuous FIFO burst.
4. Run `DualChannelBasic`; require the expected alternating PPG1/PPG2 tag sequence for each enabled LEDC slot.
5. Cover/uncover each photodiode and separately pulse each LED to confirm optical routing and absence of swapped channels.
6. Sweep LED code at a safe range while monitoring driver compliance, supply droop, and temperature.
7. Force a deliberately small software FIFO buffer and an actual FIFO overflow to confirm recovery policy.
8. Compare die temperature with a calibrated reference at room temperature and below zero if negative readings matter.

Hardware-in-loop validation is pending because no MAX86141 board was connected during this implementation.
