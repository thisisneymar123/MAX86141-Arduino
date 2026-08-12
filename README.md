# MAX86141 Arduino Library

A clean-room Arduino SPI driver for the Analog Devices MAX86141 dual-channel optical analog front end. The implementation follows the MAX86140/MAX86141 data sheet, Rev 5 (7/23), and intentionally requires `PART_ID == 0x25`.

This library acquires raw optical samples. It does **not** implement heart-rate, SpO2, SmO2, diagnosis, alarm limits, or any other medical algorithm. It is not a medical device and has not been validated for clinical decisions.

## Highlights

- Arduino `SPIClass` support, SPI mode 0, MSB first, up to 4 MHz
- Exact 3-byte register framing: address, command, data
- Explicit MAX86141 (`0x25`) versus MAX86140 (`0x24`) identification
- Strongly typed registers, masks, enumerations, and error results
- Conservative validation before any configuration write
- Configuration while shut down, per-register readback, and final timing readback
- One-CS-low FIFO burst with 5-bit tag and 19-bit value parsing
- No dynamic allocation
- Atomic die-temperature integer/fraction read

## Electrical Requirements

The bare IC is **not a 3.3 V sensor**:

| Pin group | Required supply |
| --- | --- |
| `VDD_ANA`, `VDD_DIG` | 1.7 V to 2.0 V, nominal 1.8 V |
| `VLED` | 3.1 V to 5.5 V |
| `SDI`, `SCLK`, `CSB` input high | At least 1.4 V |

Use a breakout or custom PCB with the required regulation and decoupling. Follow the data-sheet layout guidance, especially the single-point `PD_GND` connection and shielding around `PDx_IN`. `INT` is active-low open-drain and needs a suitable pull-up. Confirm that the MCU and breakout logic levels are compatible before wiring.

## SPI Wiring

| MAX86141 | Arduino / nRF52840 |
| --- | --- |
| `SCLK` | SPI SCK |
| `SDI` | SPI MOSI |
| `SDO` | SPI MISO |
| `CSB` | Any GPIO configured as chip select |
| `INT` | Optional GPIO input with pull-up |
| Grounds | Common ground, respecting the PCB layout guidance |

The examples use chip-select pin 10 only as a placeholder. Change `CS_PIN` for the actual board.

## Install and Use

Copy the repository into the Arduino libraries directory, or install its ZIP from Arduino IDE. Start with `RegisterProbe`, then use `DualChannelBasic` after the part ID is confirmed.

```cpp
#include <MAX86141.h>
using namespace max86141;

MAX86141 sensor(10);

void setup() {
  Serial.begin(115200);
  Status status = sensor.begin();
  if (status != Status::Ok) return;

  Configuration config;
  config.singlePpg = false;
  config.sequence[0] = LedSequence::Led1;
  config.sequence[1] = LedSequence::Led2;
  config.sequence[2] = LedSequence::None;
  config.ledCurrent[0] = MAX86141::ledCurrentCode(8.0f, LedRange::Milliamp31);
  config.ledCurrent[1] = MAX86141::ledCurrentCode(8.0f, LedRange::Milliamp31);
  status = sensor.configure(config);
}
```

`configure()` does not alter the caller's `Configuration`. It rejects reserved sample-rate, sequence, GPIO, and photodiode-bias encodings; holes in the LED sequence; infeasible exposure/integration/sample-rate combinations; and low-power operation above 128 sps. Keep the default `verify=true` for normal use: it checks device readback and returns the AFE to shutdown on a failed start or automatic timing clamp. Passing `verify=false` is an explicit diagnostic escape hatch that skips readback and therefore cannot detect device-side auto-adjustment.

## FIFO Contract

`readFIFO()` first reads `OVF_COUNTER`, then `FIFO_DATA_COUNT`, exactly in that order. It will not pop any item unless the supplied fixed buffer can hold the entire current FIFO count.

- `Status::BufferTooSmall`: no FIFO data was read; retry with enough capacity.
- `Status::FifoOverflow`: data loss already occurred. The reported `available` is 128 as specified by the data-sheet pseudocode. The library does not return potentially misleading mixed-age samples; decide whether to flush and resynchronize.
- `Status::Ok`: all reported items were read in one continuous FIFO burst.

## Temperature

The temperature block reports the **IC die temperature**, not skin or body temperature. `readTemperature()` reads `TEMP_INT` and `TEMP_FRAC` in one CS-low burst as required. Negative values follow the documented signed integer plus positive fractional-nibble representation (for example, `0xFE, 0x8` becomes -1.5 C). The data sheet does not explicitly illustrate a negative fractional example, so this interpretation should be confirmed against a known temperature before quantitative use.

## Validation

See [VALIDATION.md](VALIDATION.md) for commands, test coverage, and current hardware limits. See [DATASHEET_TRACEABILITY.md](DATASHEET_TRACEABILITY.md) for the requirement-to-code map and documented data-sheet ambiguities.

## Prior-Art Cross-Check

The implementation was written from the official Rev 5 data sheet, not copied from another driver. After implementation, the public MakerLabLPI library was inspected only as an independent behavioral comparison. It agrees on the address/command/data framing, `0xFF` read command, `0x00` write command, and 19-bit FIFO parsing. Important differences are documented in `VALIDATION.md`; in particular, this library deliberately uses data-sheet SPI mode 0 rather than the prior library's mode 3 and avoids its heap allocations and caller-array mutation.

## License

MIT. See [LICENSE](LICENSE).
