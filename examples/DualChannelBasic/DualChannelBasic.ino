#include <MAX86141.h>

using namespace max86141;

constexpr uint8_t CS_PIN = 10; // Change to your board wiring.
MAX86141 sensor(CS_PIN);
FifoItem fifo[128];

void fail(Status status) {
  Serial.print("MAX86141 error: ");
  Serial.println(MAX86141::statusString(status));
  while (true) delay(1000);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  Status status = sensor.begin();
  if (status != Status::Ok) fail(status);

  Configuration config;
  config.singlePpg = false;
  config.lowPower = true;
  config.sampleRate = SampleRate::Sps25;
  config.integrationTime = IntegrationTime::Us117_3;
  config.sequence[0] = LedSequence::Led1;
  config.sequence[1] = LedSequence::Led2;
  config.sequence[2] = LedSequence::None;
  config.ledRange[0] = LedRange::Milliamp31;
  config.ledRange[1] = LedRange::Milliamp31;
  config.ledCurrent[0] = MAX86141::ledCurrentCode(8.0f, config.ledRange[0]);
  config.ledCurrent[1] = MAX86141::ledCurrentCode(8.0f, config.ledRange[1]);

  status = sensor.configure(config, true);
  if (status != Status::Ok) fail(status);
}

void loop() {
  FifoReadResult result;
  const Status status = sensor.readFIFO(fifo, 128, result);
  if (status == Status::FifoOverflow) {
    Serial.print("FIFO overflow, lost count: ");
    Serial.println(result.overflowCount);
    sensor.flushFifo();
    return;
  }
  if (status != Status::Ok) fail(status);

  for (uint16_t i = 0; i < result.read; ++i) {
    Serial.print(static_cast<uint8_t>(fifo[i].tag));
    Serial.print(',');
    Serial.println(fifo[i].value);
  }
}

