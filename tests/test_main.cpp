#include <cstdlib>
#include <iostream>
#include <map>
#include <vector>

#include "MAX86141.h"

using namespace max86141;

unsigned long fakeMillis = 0;
static std::vector<uint8_t> pinEvents;
void pinMode(uint8_t, uint8_t) {}
void digitalWrite(uint8_t, uint8_t value) { pinEvents.push_back(value); }
void delay(unsigned long ms) { fakeMillis += ms; }
unsigned long millis() { return fakeMillis; }
SPIClass SPI;

class FakeSPI : public SPIClass {
 public:
  std::map<uint8_t, uint8_t> registers;
  std::vector<uint8_t> tx;
  std::vector<std::vector<uint8_t> > transactions;
  std::vector<uint8_t> fifoBytes;
  bool active = false;
  uint8_t phase = 0;
  uint8_t address = 0;
  uint8_t command = 0;
  size_t fifoIndex = 0;
  bool keepResetSet = false;
  bool clampTimingOnStart = false;
  bool mismatchSystemReadAfterStart = false;

  void beginTransaction(SPISettings settings) override {
    SPIClass::beginTransaction(settings);
    active = true; phase = 0; tx.clear();
  }
  uint8_t transfer(uint8_t value) override {
    tx.push_back(value);
    if (phase == 0) { address = value; ++phase; return 0; }
    if (phase == 1) { command = value; ++phase; return 0; }
    if (command == SPI_WRITE_COMMAND) {
      registers[address] = value;
      if (address == REG_SYSTEM_CONTROL && (value & SYSTEM_RESET) && !keepResetSet)
        registers[address] = static_cast<uint8_t>(value & ~SYSTEM_RESET);
      if (address == REG_SYSTEM_CONTROL && (value & SYSTEM_SHUTDOWN) == 0 && clampTimingOnStart)
        registers[REG_PPG_CONFIG_2] ^= 0x08;
      ++phase; return 0;
    }
    uint8_t result = 0;
    if (address == REG_FIFO_DATA) {
      result = fifoIndex < fifoBytes.size() ? fifoBytes[fifoIndex++] : 0;
    } else if (address == REG_DIE_TEMP_INTEGER && phase >= 3) {
      result = registers[REG_DIE_TEMP_FRACTION];
    } else {
      result = registers[address];
      if (address == REG_SYSTEM_CONTROL && mismatchSystemReadAfterStart &&
          (registers[address] & SYSTEM_SHUTDOWN) == 0) {
        result ^= SYSTEM_LOW_POWER;
      }
      if (address == REG_DIE_TEMP_CONFIG && (result & TEMP_ENABLE))
        registers[address] = 0;
    }
    ++phase; return result;
  }
  void endTransaction() override {
    transactions.push_back(tx); active = false;
  }
  void clearLog() { transactions.clear(); tx.clear(); pinEvents.clear(); }
};

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << __FILE__ << ':' << __LINE__ << " " #x "\n"; ++failures; } } while (0)

static MAX86141 makeReady(FakeSPI &spi) {
  spi.registers[REG_PART_ID] = PART_ID_MAX86141;
  MAX86141 sensor(7, spi);
  CHECK(sensor.begin(false) == Status::Ok);
  spi.clearLog();
  return sensor;
}

static void testFramesAndIdentity() {
  FakeSPI spi;
  spi.registers[REG_PART_ID] = PART_ID_MAX86141;
  MAX86141 sensor(7, spi, 4000000);
  CHECK(sensor.begin(false) == Status::Ok);
  CHECK(spi.lastSettings.clockHz == 4000000);
  CHECK(spi.lastSettings.order == MSBFIRST);
  CHECK(spi.lastSettings.mode == SPI_MODE0);
  CHECK(spi.transactions.size() == 1);
  CHECK(spi.transactions[0].size() == 3);
  CHECK(spi.transactions[0][0] == REG_PART_ID);
  CHECK(spi.transactions[0][1] == 0xFF);
  CHECK(pinEvents.size() >= 3 && pinEvents[pinEvents.size() - 2] == LOW && pinEvents.back() == HIGH);

  FakeSPI oneChannel;
  oneChannel.registers[REG_PART_ID] = PART_ID_MAX86140;
  MAX86141 wrong(7, oneChannel);
  CHECK(wrong.begin(false) == Status::WrongPartMax86140);
  MAX86141 tooFast(7, spi, 4000001);
  CHECK(tooFast.begin(false) == Status::SpiClockTooHigh);
}

static void testWriteAndReset() {
  FakeSPI spi;
  MAX86141 sensor = makeReady(spi);
  CHECK(sensor.writeRegister(REG_LED1_PA, 0x42) == Status::Ok);
  CHECK(spi.transactions.back().size() == 3);
  CHECK(spi.transactions.back()[0] == REG_LED1_PA);
  CHECK(spi.transactions.back()[1] == 0x00);
  CHECK(spi.transactions.back()[2] == 0x42);
  CHECK(sensor.softReset() == Status::Ok);
  const size_t n = spi.transactions.size();
  CHECK(n >= 4);
  CHECK(spi.transactions[n - 3][0] == REG_SYSTEM_CONTROL);
  CHECK(spi.transactions[n - 2][0] == REG_INTERRUPT_STATUS_1);
  CHECK(spi.transactions[n - 1][0] == REG_INTERRUPT_STATUS_2);

  FakeSPI stuck;
  MAX86141 stuckSensor = makeReady(stuck);
  stuck.keepResetSet = true;
  CHECK(stuckSensor.softReset(2) == Status::ResetTimeout);
}

static void testValidation() {
  FakeSPI spi;
  MAX86141 sensor = makeReady(spi);
  Configuration c;
  CHECK(sensor.validate(c) == Status::Ok);
  c.sequence[1] = LedSequence::None;
  c.sequence[2] = LedSequence::Led2;
  CHECK(sensor.validate(c) == Status::InvalidLedSequence);
  c = Configuration(); c.pd1Bias = static_cast<PhotodiodeBias>(2);
  CHECK(sensor.validate(c) == Status::InvalidPhotodiodeBias);
  c = Configuration(); c.lowPower = true; c.sampleRate = SampleRate::Sps256;
  CHECK(sensor.validate(c) == Status::LowPowerRateTooHigh);
  c = Configuration(); c.lowPower = false; c.sampleRate = SampleRate::Sps4096;
  c.integrationTime = IntegrationTime::Us117_3;
  CHECK(sensor.validate(c) == Status::UnsupportedTiming);
  c = Configuration(); c.sampleRate = static_cast<SampleRate>(0x14);
  CHECK(sensor.validate(c) == Status::InvalidSampleRate);
  c = Configuration(); c.burstEnabled = true; c.sampleRate = SampleRate::Sps8;
  CHECK(sensor.validate(c) == Status::UnsupportedTiming);
  c = Configuration(); c.interruptEnable1 = 0x01;
  CHECK(sensor.validate(c) == Status::InvalidArgument);
  c = Configuration(); c.interruptEnable2 = 0x02;
  CHECK(sensor.validate(c) == Status::InvalidArgument);
}

static void testConfigurationBytesAndImmutability() {
  FakeSPI spi;
  MAX86141 sensor = makeReady(spi);
  Configuration c;
  c.singlePpg = false; c.lowPower = true;
  c.ppg1Range = AdcRange::Microamps16; c.ppg2Range = AdcRange::Microamps8;
  c.integrationTime = IntegrationTime::Us58_7;
  c.sampleRate = SampleRate::Sps64; c.averaging = SampleAverage::Avg4;
  c.ledSettling = LedSettling::Us8; c.digitalFilter = DigitalFilter::FDM;
  c.sequence[0] = LedSequence::Led1; c.sequence[1] = LedSequence::Led2;
  c.ledCurrent[0] = 0x11; c.ledCurrent[1] = 0x22;
  c.ledRange[0] = LedRange::Milliamp31;
  c.ledRange[1] = LedRange::Milliamp62;
  c.ledRange[2] = LedRange::Milliamp93;
  c.ledRange[3] = LedRange::Milliamp124;
  c.fifoAlmostFull = 0x10;
  const uint8_t originalCurrent = c.ledCurrent[0];
  const LedRange originalRange = c.ledRange[0];
  CHECK(sensor.configure(c, true) == Status::Ok);
  CHECK(spi.registers[REG_PPG_CONFIG_1] == 0x1A); // ranges 1/2 and TINT 2
  CHECK(spi.registers[REG_PPG_CONFIG_2] == 0x6A); // rate 0x0D, avg 2
  CHECK(spi.registers[REG_PPG_CONFIG_3] == 0xA0); // settling 2, FDM
  CHECK(spi.registers[REG_LED_SEQUENCE_1] == 0x21);
  CHECK(spi.registers[REG_LED_RANGE_1] == 0x24);
  CHECK(spi.registers[REG_LED_RANGE_2] == 0x03);
  CHECK((spi.registers[REG_SYSTEM_CONTROL] & SYSTEM_SHUTDOWN) == 0);
  CHECK((spi.registers[REG_SYSTEM_CONTROL] & SYSTEM_LOW_POWER) != 0);
  CHECK(c.ledCurrent[0] == originalCurrent && c.ledRange[0] == originalRange);

  FakeSPI clampedSpi;
  MAX86141 clampedSensor = makeReady(clampedSpi);
  clampedSpi.clampTimingOnStart = true;
  Configuration clampedConfig;
  CHECK(clampedSensor.configure(clampedConfig, true) == Status::VerifyFailed);
  CHECK((clampedSpi.registers[REG_SYSTEM_CONTROL] & SYSTEM_SHUTDOWN) != 0);

  FakeSPI startMismatchSpi;
  MAX86141 startMismatchSensor = makeReady(startMismatchSpi);
  startMismatchSpi.mismatchSystemReadAfterStart = true;
  Configuration startMismatchConfig;
  CHECK(startMismatchSensor.configure(startMismatchConfig, true) == Status::VerifyFailed);
  CHECK((startMismatchSpi.registers[REG_SYSTEM_CONTROL] & SYSTEM_SHUTDOWN) != 0);
}

static void testFifo() {
  FakeSPI spi;
  MAX86141 sensor = makeReady(spi);
  spi.registers[REG_FIFO_OVERFLOW_COUNTER] = 0;
  spi.registers[REG_FIFO_DATA_COUNTER] = 2;
  // tag 1, value 0x12345; tag 7, value 0x54321
  spi.fifoBytes = {static_cast<uint8_t>((1U << 3) | 0x01), 0x23, 0x45,
                   static_cast<uint8_t>((7U << 3) | 0x05), 0x43, 0x21};
  FifoItem items[2]; FifoReadResult result;
  CHECK(sensor.readFIFO(items, 2, result) == Status::Ok);
  CHECK(result.read == 2 && result.available == 2);
  CHECK(items[0].tag == FifoTag::Ppg1Ledc1 && items[0].value == 0x12345);
  CHECK(items[1].tag == FifoTag::Ppg2Ledc1 && items[1].value == 0x54321);
  CHECK(spi.transactions.size() == 3); // OVF, count, one FIFO burst
  CHECK(spi.transactions[0][0] == REG_FIFO_OVERFLOW_COUNTER);
  CHECK(spi.transactions[1][0] == REG_FIFO_DATA_COUNTER);
  CHECK(spi.transactions[2].size() == 8);
  CHECK(spi.transactions[2][0] == REG_FIFO_DATA && spi.transactions[2][1] == 0xFF);

  spi.clearLog(); spi.registers[REG_FIFO_DATA_COUNTER] = 3;
  CHECK(sensor.readFIFO(items, 2, result) == Status::BufferTooSmall);
  CHECK(spi.transactions.size() == 2); // no data popped
  spi.clearLog(); spi.registers[REG_FIFO_OVERFLOW_COUNTER] = 4;
  CHECK(sensor.readFIFO(items, 2, result) == Status::FifoOverflow);
  CHECK(result.available == 128 && result.overflowCount == 4);
  spi.clearLog(); spi.registers[REG_FIFO_OVERFLOW_COUNTER] = 0;
  spi.registers[REG_FIFO_DATA_COUNTER] = 129;
  CHECK(sensor.readFIFO(items, 2, result) == Status::FifoCountInvalid);
}

static void testHelpersAndTemperature() {
  CHECK(MAX86141::ledCurrentCode(31.0f, LedRange::Milliamp31) == 255);
  CHECK(MAX86141::ledCurrentCode(15.5f, LedRange::Milliamp31) == 128);
  CHECK(MAX86141::ledCurrentMilliamp(255, LedRange::Milliamp124) == 124.0f);
  FakeSPI spi; MAX86141 sensor = makeReady(spi);
  spi.registers[REG_DIE_TEMP_INTEGER] = static_cast<uint8_t>(-2);
  spi.registers[REG_DIE_TEMP_FRACTION] = 8;
  float value = 0;
  CHECK(sensor.readTemperature(value) == Status::Ok);
  CHECK(value == -1.5f);
  CHECK(spi.transactions.back().size() == 4); // address, command, int, fraction
}

int main() {
  testFramesAndIdentity();
  testWriteAndReset();
  testValidation();
  testConfigurationBytesAndImmutability();
  testFifo();
  testHelpersAndTemperature();
  if (failures) { std::cerr << failures << " test(s) failed\n"; return EXIT_FAILURE; }
  std::cout << "All MAX86141 host tests passed\n";
  return EXIT_SUCCESS;
}
