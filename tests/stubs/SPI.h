#ifndef TEST_SPI_H
#define TEST_SPI_H

#include <stdint.h>
#include <vector>

struct SPISettings {
  SPISettings(uint32_t clock, uint8_t bitOrder, uint8_t dataMode)
      : clockHz(clock), order(bitOrder), mode(dataMode) {}
  uint32_t clockHz;
  uint8_t order;
  uint8_t mode;
};

class SPIClass {
 public:
  virtual ~SPIClass() {}
  virtual void begin() {}
  virtual void beginTransaction(SPISettings settings) { lastSettings = settings; }
  virtual uint8_t transfer(uint8_t value) { (void)value; return 0; }
  virtual void endTransaction() {}
  SPISettings lastSettings{0, 0, 0};
};

extern SPIClass SPI;

#endif

