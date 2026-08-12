#include <MAX86141.h>

constexpr uint8_t CS_PIN = 10; // Change to your board wiring.
MAX86141 sensor(CS_PIN);

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  const MAX86141Status status = sensor.begin(false);
  Serial.print("Probe: ");
  Serial.println(MAX86141::statusString(status));

  uint8_t partId = 0;
  const MAX86141Status idStatus = sensor.identify(partId);
  Serial.print("PART_ID = 0x");
  Serial.println(partId, HEX);
  if (idStatus == MAX86141Status::WrongPartMax86140) {
    Serial.println("MAX86140 found: one PPG channel, not MAX86141.");
  }
}

void loop() {}

