# Data-Sheet Traceability

Source of truth: Analog Devices, **MAX86140/MAX86141 Best-in-Class Optical Pulse Oximeter and Heart-Rate Sensor for Wearable Health**, document `19-100051`, Rev 5, 7/23.

| Requirement | Rev 5 location | Implementation / test |
| --- | --- | --- |
| SPI maximum 4 MHz | Electrical Characteristics, p. 8 | `SPI_MAX_CLOCK_HZ`; `begin()` rejects higher clocks; host frame test |
| Clock idle low, input sampled rising, output changes falling | SPI Timing, p. 53 | `SPI_MODE0`, `MSBFIRST`; host frame test |
| 24-clock register frame | SPI Timing, pp. 53-54 | `rawRead()`, `rawWrite()`; exact-frame tests |
| Address then read/write command then data | SPI Timing, pp. 53-54 | `SPI_READ_COMMAND`, `SPI_WRITE_COMMAND`; frame tests and prior-art cross-check |
| MAX86141 part ID 0x25; MAX86140 0x24 | Part ID, p. 87 | `begin()`, `identify()`; identity tests |
| 128-item FIFO and 3-byte items | FIFO Configuration, pp. 14, 17-20, 54 | `FIFO_DEPTH`, `readFIFO()`; burst/capacity tests |
| Read overflow immediately before FIFO; overflow means 128 available | pp. 17, 19 | `fifoAvailable()` reads OVF then count; order/overflow tests |
| All FIFO words in one burst | SPI FIFO Burst, p. 54 | One transaction in `readFIFO()`; transaction-count test |
| 5-bit tag and 19-bit optical value | Table 3, p. 16; Table 6, p. 20 | `FifoTag`, parse mask `0x7FFFF`; tag/value tests |
| LED sequence ends at first NONE | p. 14 | Contiguous-sequence validation; negative test |
| LED sequence reserved D-F | Table 2, p. 15 | `LedSequence` stops at C; validation test |
| Sample-rate codes 14-1F reserved | PPG Config 2, p. 69 | `SampleRate` and validation; negative test |
| Exposure/TINT maximum sample rates | p. 70 | `maximumSps()` table and `validateTiming()`; negative test |
| Low-power sample-rate limit | pp. 14 and 65 | Conservative 128-sps validation; test |
| Photodiode bias recommended values only | Table 16, p. 49; p. 73 | `PhotodiodeBias`, validation; negative test |
| LED sequence/current/range packing | pp. 74-78 | Packing helpers and `configure()`; exact-byte and non-mutation test |
| Configuration is retained and writable in shutdown | System Control, p. 65; initialization example, p. 21 | `configure()` asserts SHDN, writes/verifies, flushes, then starts |
| Device can auto-clamp infeasible settings | pp. 69-72 | Final `PPG_CONFIG_2/3` readback; simulated-clamp test |
| Burst rate and averaging feasibility | pp. 70-72 | Exact maximum-average table in timing validation; negative test |
| Reset self-clears; clear both status registers | p. 65; initialization example p. 21 | `softReset()` poll, >=1 ms wait, then status 1/2 reads; order and timeout tests |
| Temperature conversion and 0.0625 C fraction | pp. 6, 84 | Temperature API, ready timeout, conversion helper |
| Integer and fraction must be one burst | p. 84 | Single CS-low transaction from `0x41`; transaction-length test |

## Explicit Ambiguities and Decisions

1. **Read/write command byte:** The figure labels the second byte `R/W` but does not print its numeric byte values in extracted text. The library uses `0x00` for write and `0xFF` for read, independently corroborated by the existing MakerLabLPI driver and working MAX86141 convention. On-wire tests lock these values.
2. **SPI mode:** The timing narrative states input data is strobed on rising edges and output changes on falling edges, which corresponds to mode 0. The library follows that text even though one public prior driver selects mode 3.
3. **Low-power ceiling:** Page 14 says 128 sps and page 65 says 256 sps. The library chooses the more conservative 128-sps ceiling.
4. **Die-temperature negatives:** `TEMP_INT` is signed two's complement and `TEMP_FRAC` is described as positive increments. The implemented formula is `signed integer + fraction/16`. Hardware validation at a negative known temperature remains advisable.
5. **GPIO table:** Codes `0x0` through `0xA` are public. `0xA` is the one-shot sample-sync mode added in a later revision; `0xB` through `0xF` are rejected.
