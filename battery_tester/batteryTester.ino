#include <Arduino.h>
#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

#if !defined(__AVR_ATtiny85__)
#error "Select ATtiny85 as the target MCU"
#endif
#ifdef DISABLEMILLIS
#error "Enable millis/micros for the timed load pulse"
#endif

constexpr uint16_t referenceMv = 4096;  // LM4040BIZ-4.1
constexpr uint16_t invalidMv = UINT16_MAX;
constexpr uint8_t bandgapChannel = 0x0C;
// Last five EEPROM bytes: calibration type, value, and its complement.
constexpr uint16_t calibrationBase = E2END + 1 - 5;
constexpr uint8_t bandgapTag = 0xB1;  // Internal reference, in mV.
constexpr uint8_t shuntTag = 0xB2;    // External reference, in ADC counts.
constexpr uint16_t minBandgapMv = 970, maxBandgapMv = 1230;

constexpr uint8_t sda = _BV(PB0), scl = _BV(PB2), loadGate = _BV(PB4);
constexpr uint8_t oledAddress = 0x3D;
enum Screen { WAITING, RESULT, TOO_HIGH, REF_ERROR };
enum Band { LOW_CHARGE, MID_CHARGE, HIGH_CHARGE };
enum CalibrationFault { SHUNT_INPUT = 1, EEPROM_VERIFY = 4, SHUNT_UNSTABLE = 5 };

static uint8_t screen = WAITING;
static uint16_t loadedMv, calibrationValue;
static uint8_t calibrationType;
static uint8_t calibrationFault = SHUNT_INPUT;
static uint16_t meterCount;
static bool nimh, dirty = true, oledReady;
static uint32_t lastOledAttempt;

static bool oledAck;
static void i2cByte(uint8_t value) {
  if (!oledAck) return;
  for (uint8_t mask = 0x80; mask; mask >>= 1) {
    if (value & mask) DDRB &= ~sda;
    else DDRB |= sda;
    _delay_us(4);
    DDRB &= ~scl;
    _delay_us(5);
    DDRB |= scl;
  }
  DDRB &= ~sda;
  _delay_us(4);
  DDRB &= ~scl;
  _delay_us(5);
  oledAck = !(PINB & sda);
  DDRB |= scl;
}

static void oledStart(uint8_t control) {
  oledAck = (PINB & (sda | scl)) == (sda | scl);
  DDRB |= sda;
  _delay_us(5);
  DDRB |= scl;
  i2cByte(oledAddress << 1);
  i2cByte(control);
}

static bool oledStop() {
  DDRB |= sda;
  _delay_us(4);
  DDRB &= ~scl;
  _delay_us(5);
  DDRB &= ~sda;
  _delay_us(5);
  return oledAck;
}

static bool startPixels(uint8_t firstCol, uint8_t lastCol, uint8_t firstRow, uint8_t lastRow) {
  oledStart(0x00);
  i2cByte(0x15); i2cByte(firstCol); i2cByte(lastCol);
  i2cByte(0x75); i2cByte(firstRow); i2cByte(lastRow);
  if (!oledStop()) return false;
  oledStart(0x40);
  return true;
}

static bool initOled() {
  static const uint8_t commands[] PROGMEM = {
    0xFD,0x12, 0xAE, 0x2E, 0xA0,0x51, 0xA1,0, 0xA2,0, 0xA8,0x7F,
    0xAB,1, 0xB1,0x11, 0xB3,0, 0xB6,4, 0xBC,8, 0xBE,0x0F,
    0xD5,0x62, 0xB9, 0x81,0x80, 0xA4
  };
  oledStart(0x00);
  for (uint8_t i = 0; i < sizeof commands; ++i) i2cByte(pgm_read_byte(commands+i));
  if (!oledStop() || !startPixels(0, 63, 0, 127)) return false;
  for (uint16_t i = 0; i < 8192 && oledAck; ++i) i2cByte(0);
  return oledStop();
}

struct Glyph { char code; uint8_t columns[5]; };
static const Glyph font[] PROGMEM = {
  {'0',{0x3E,0x51,0x49,0x45,0x3E}}, {'1',{0,0x42,0x7F,0x40,0}},
  {'2',{0x42,0x61,0x51,0x49,0x46}}, {'3',{0x21,0x41,0x45,0x4B,0x31}},
  {'4',{0x18,0x14,0x12,0x7F,0x10}}, {'5',{0x27,0x45,0x45,0x45,0x39}},
  {'6',{0x3C,0x4A,0x49,0x49,0x30}}, {'7',{1,0x71,9,5,3}},
  {'8',{0x36,0x49,0x49,0x49,0x36}}, {'9',{6,0x49,0x49,0x29,0x1E}},
  {'R',{0x7F,9,0x19,0x29,0x46}}, {'E',{0x7F,0x49,0x49,0x49,0x41}},
  {'F',{0x7F,9,9,9,1}}, {'A',{0x7E,0x11,0x11,0x11,0x7E}}, {'C',{0x3E,0x41,0x41,0x41,0x22}},
  {'D',{0x7F,0x41,0x41,0x22,0x1C}}, {'H',{0x7F,8,8,8,0x7F}},
  {'I',{0,0x41,0x7F,0x41,0}}, {'M',{0x7F,2,4,2,0x7F}},
  {'N',{0x7F,4,8,0x10,0x7F}}, {'V',{0x1F,0x20,0x40,0x20,0x1F}},
  {'a',{0x20,0x54,0x54,0x54,0x78}}, {'e',{0x38,0x54,0x54,0x54,0x18}},
  {'i',{0,0x44,0x7D,0x40,0}}, {'k',{0,0x7F,0x10,0x28,0x44}},
  {'l',{0,0x41,0x7F,0x40,0}}, {'n',{0x7C,8,4,4,0x78}},
  {'r',{0x7C,8,4,4,8}}, {'s',{0x48,0x54,0x54,0x54,0x24}},
  {'t',{4,0x3F,0x44,0x40,0x20}}, {'.',{0,0x60,0x60,0,0}},
  {'-',{8,8,8,8,8}}, {'~',{8,4,8,0x10,8}},
  {'%',{0x63,0x13,8,0x64,0x63}}, {'>',{0,0x41,0x22,0x14,8}}
};

static bool drawText(uint8_t y, const char *line) {
  uint8_t columns[64] = {};
  size_t length = strlen(line);
  if (length > 10) return false;
  uint8_t x = (sizeof columns - length * 6) / 2;
  for (; *line; ++line, x += 6) {
    for (uint8_t i = 0; i < sizeof(font)/sizeof(font[0]); ++i) {
      if (pgm_read_byte(&font[i].code) == *line) {
        memcpy_P(columns + x, font[i].columns, 5);
        break;
      }
    }
  }
  if (!startPixels(0, 63, y, y+13)) return false;
  for (uint8_t row = 0; row < 14 && oledAck; ++row) {
    uint8_t mask = _BV(row / 2);
    for (uint8_t col : columns) i2cByte((col & mask) ? 0xFF : 0);
  }
  return oledStop();
}

static const uint16_t faces[3][16] PROGMEM = {
  {0x07e0, 0x1818, 0x2004, 0x4002, 0x4862, 0x8461, 0x8201, 0x8201, 0x8201, 0x8201, 0x8461, 0x4862, 0x4002, 0x2004, 0x1818, 0x07e0},
  {0x07e0, 0x1818, 0x2004, 0x4002, 0x4462, 0x8461, 0x8401, 0x8401, 0x8401, 0x8401, 0x8461, 0x4462, 0x4002, 0x2004, 0x1818, 0x07e0},
  {0x07e0, 0x1818, 0x2004, 0x4002, 0x4262, 0x8461, 0x8801, 0x8801, 0x8801, 0x8801, 0x8461, 0x4262, 0x4002, 0x2004, 0x1818, 0x07e0},
};

static uint8_t chargeBand(uint16_t mv, bool isNimh) {
  if (mv < (isNimh ? 1150 : 1100)) return LOW_CHARGE;
  if (mv < (isNimh ? 1300 : 1350)) return MID_CHARGE;
  return HIGH_CHARGE;
}

static bool paintScreen() {
  char chemistry[9], reading[11], range[10] = {};
  strcpy_P(chemistry, nimh ? PSTR("NiMH") : PSTR("Alkaline"));
  uint8_t band = chargeBand(loadedMv, nimh);
  if (screen == RESULT) {
    snprintf_P(reading, sizeof reading, PSTR("%u.%03u V"),
               loadedMv / 1000U, loadedMv % 1000U);
    strcpy_P(range, band == LOW_CHARGE ? PSTR("~0-20%") :
                    band == MID_CHARGE ? PSTR("~20-80%") : PSTR("~80-100%"));
  } else {
    strcpy_P(reading, screen == REF_ERROR ? PSTR("REF") :
                      screen == TOO_HIGH ? PSTR(">1.70 V") : PSTR("Insert AA"));
  }

  if (!drawText(8, chemistry) || !drawText(36, reading) || !drawText(64, range)) return false;
  if (!startPixels(24, 39, 88, 119)) return false;
  for (uint8_t row = 0; row < 32 && oledAck; ++row) {
    uint16_t mask = uint16_t(1) << (row / 2);
    for (uint8_t col = 0; col < 16; ++col) {
      bool lit = screen == RESULT && (pgm_read_word(&faces[band][col]) & mask);
      i2cByte(lit ? 0xFF : 0);
    }
  }
  if (!oledStop()) return false;
  oledStart(0x00);
  i2cByte(0xAF);
  return oledStop();
}

static void updateOled() {
  if (!dirty) return;
  if (!oledReady) {
    if (millis() - lastOledAttempt < 500) return;
    lastOledAttempt = millis();
    if (!initOled()) return;
  }
  oledReady = paintScreen();
  dirty = !oledReady;
}

static uint16_t readAdc() {
  ADCSRA |= _BV(ADSC);
  while (ADCSRA & _BV(ADSC)) {}
  return ADC;
}

static uint16_t readChannel(uint8_t channel) {
  ADMUX = channel;  // REFS2:0 = 000 selects VCC and leaves SDA on PB0.
  // ATtiny85 datasheet Table 17-4, note 2: allow at least 1 ms for VBG.
  if (channel == bandgapChannel) _delay_ms(1.2);
  readAdc();        // Discard the first conversion after switching channels.
  return readAdc();
}

static bool plausibleBandgap(uint16_t mv) {
  return mv >= minBandgapMv && mv <= maxBandgapMv;
}

static bool isShuntReading(uint16_t count) {
  // 4.096 V on a nominal 5 V rail. With the calibration link removed,
  // the OLED pull-up takes an idle clock to VCC (about 1023 counts).
  return count >= 740 && count <= 960;
}

static uint16_t readCalibration() {
  calibrationType = eeprom_read_byte((const uint8_t *)calibrationBase);
  uint16_t value = eeprom_read_word((const uint16_t *)(calibrationBase + 1));
  uint16_t check = eeprom_read_word((const uint16_t *)(calibrationBase + 3));
  bool valid = (calibrationType == bandgapTag && plausibleBandgap(value)) ||
               (calibrationType == shuntTag && isShuntReading(value));
  return valid && check == uint16_t(~value) ? value : 0;
}

static uint16_t saveCalibration(uint8_t type, uint16_t value) {
  if (calibrationType == type && calibrationValue == value) return value;
  // Commit the tag last. An interrupted write can be retried on reboot.
  eeprom_update_byte((uint8_t *)calibrationBase, 0);
  eeprom_update_word((uint16_t *)(calibrationBase + 1), value);
  eeprom_update_word((uint16_t *)(calibrationBase + 3), uint16_t(~value));
  eeprom_update_byte((uint8_t *)calibrationBase, type);
  calibrationFault = EEPROM_VERIFY;
  uint16_t saved = readCalibration();
  return calibrationType == type && saved == value ? saved : 0;
}

static uint16_t calibrate() {
  uint16_t shuntSum = 0, bgSum = 0;
  uint16_t shuntLow = UINT16_MAX, shuntHigh = 0;
  uint16_t bgLowMv = UINT16_MAX, bgHighMv = 0;
  for (uint8_t i = 0; i < 32; ++i) {
    uint16_t shunt = readChannel(1);
    meterCount = shunt;
    calibrationFault = SHUNT_INPUT;
    if (!isShuntReading(shunt)) return 0;
    if (shunt < shuntLow) shuntLow = shunt;
    if (shunt > shuntHigh) shuntHigh = shunt;
    uint16_t bg = readChannel(bandgapChannel);
    meterCount = bg;
    uint16_t sampleMv = (uint32_t(referenceMv) * bg + shunt / 2) / shunt;
    if (sampleMv < bgLowMv) bgLowMv = sampleMv;
    if (sampleMv > bgHighMv) bgHighMv = sampleMv;
    shuntSum += shunt;
    bgSum += bg;
  }
  if (plausibleBandgap(bgLowMv) && plausibleBandgap(bgHighMv) && bgHighMv - bgLowMv <= 40) {
    return saveCalibration(bandgapTag, (uint32_t(referenceMv) * bgSum + shuntSum / 2) / shuntSum);
  }
  // The internal reading is unreliable. Use only the external reference if
  // its readings stayed within about 1% on the regulated 5 V supply.
  meterCount = (shuntSum + 16) / 32;
  calibrationFault = SHUNT_UNSTABLE;
  if (shuntHigh - shuntLow > 8) return 0;
  return saveCalibration(shuntTag, meterCount);
}

// JP1 can ground PB1. Only its internal pull-up ever drives the meter high.
static void setMeterPin(bool high) {
  if (high) {
    DDRB &= ~_BV(PB1);
    PORTB |= _BV(PB1);
  } else {
    PORTB &= ~_BV(PB1);
    DDRB |= _BV(PB1);
  }
}

static void indicateCalibrationSaved() {
  for (;;) {
    setMeterPin(false);
    delay(1000);
    setMeterPin(true);
    delay(1000);
  }
}

static void reportCalibrationFault() {
  // A low pause separates each group, including when the reading is full scale.
  setMeterPin(false);
  delay(2500);
  for (uint8_t i = 0; i < calibrationFault; ++i) {
    setMeterPin(true);
    delay(1000);
    setMeterPin(false);
    delay(1000);
  }
  // Encode the captured ADC count as duty cycle. A DC voltmeter on PB1 reads
  // approximately count * VCC / 1024 for eight seconds.
  uint32_t start = millis();
  while (millis() - start < 8000) {
    if (meterCount) {
      setMeterPin(true);
      delayMicroseconds(meterCount * 8U);
    }
    if (meterCount < 1023) {
      setMeterPin(false);
      delayMicroseconds((1024U - meterCount) * 8U);
    }
  }
  setMeterPin(true);  // Restore the jumper input for the next UI update.
}

static bool accumulatePair(uint16_t &cellSum, uint16_t &refSum) {
  uint16_t cell = readChannel(3);
  uint16_t reference = calibrationValue;
  if (calibrationType == bandgapTag) {
    reference = readChannel(bandgapChannel);
    if (reference < 175 || reference > 290) return false;
  }
  cellSum += cell;
  refSum += reference;
  return true;
}

static uint16_t millivolts(uint16_t cellSum, uint16_t refSum) {
  uint16_t scaleMv = calibrationType == shuntTag ? referenceMv : calibrationValue;
  return (uint32_t(cellSum) * scaleMv + refSum / 2) / refSum;
}

static uint16_t testCell() {
  PORTB |= loadGate;
  uint32_t start = micros();
  uint16_t cellSum = 0, refSum = 0;
  for (uint8_t i = 0; i < 8; ++i) {
    uint32_t sampleAt = 230000UL + i * 2500UL;
    while (micros() - start < sampleAt) {}
    if (!accumulatePair(cellSum, refSum)) {
      PORTB &= ~loadGate;
      return invalidMv;
    }
  }
  while (micros() - start < 250000UL) {}
  PORTB &= ~loadGate;
  return millivolts(cellSum, refSum);
}

static void setScreen(uint8_t next) {
  if (next != screen) {
    screen = next;
    dirty = true;
  }
}

static void pollCell() {
  static uint16_t anchor;
  static uint8_t stableSamples, emptySamples;
  static bool awaitingRemoval;
  uint16_t cellSum = 0, refSum = 0;
  if (!accumulatePair(cellSum, refSum)) {
    stableSamples = emptySamples = 0;
    if (!awaitingRemoval) setScreen(REF_ERROR);
    return;
  }

  uint16_t mv = millivolts(cellSum, refSum);
  if (awaitingRemoval) {
    // Removal hysteresis and four quiet polls prevent repeated load pulses.
    if (mv >= 75) emptySamples = 0;
    else if (++emptySamples == 4) {
      emptySamples = 0;
      awaitingRemoval = false;
      setScreen(WAITING);
    }
    return;
  }
  if (mv < 100 || mv > 1700) {
    stableSamples = 0;
    setScreen(mv > 1700 ? TOO_HIGH : WAITING);
    return;
  }
  setScreen(WAITING);
  if (!stableSamples || abs(int(mv) - int(anchor)) > 15) {
    anchor = mv;
    stableSamples = 1;
  } else if (++stableSamples == 5) {
    stableSamples = 0;
    loadedMv = testCell();
    awaitingRemoval = true;
    setScreen(loadedMv == invalidMv ? REF_ERROR : RESULT);
  }
}

void setup() {
  PORTB &= ~(loadGate | sda | scl | _BV(PB3));
  DDRB &= ~(sda | scl | _BV(PB1) | _BV(PB3));
  DDRB |= loadGate;
  PORTB |= _BV(PB1);
  DIDR0 |= _BV(ADC3D);
  // REFS2:0 = 000 selects VCC as the reference and keeps PB0 available for SDA.
  ADMUX = 3;  // Single-ended ADC3 on PB3 (physical pin 2).
  // Choose a divider giving 125 kHz at both supported internal clocks.
#if F_CPU == 1000000UL
  ADCSRA = _BV(ADEN) | _BV(ADPS1) | _BV(ADPS0);
#elif F_CPU == 8000000UL
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1);
#else
#error "Select the internal 1 MHz or 8 MHz clock"
#endif
  calibrationValue = readCalibration();
  if (!calibrationValue) {
    // Startup sign of life before the first ADC conversion on an uncalibrated chip.
    setMeterPin(false);
    delay(2000);
    setMeterPin(true);
  }
  delay(250);  // OLED power-on reset and ADC reference settling time
  readAdc();   // discard the first conversion after enabling the reference
  // The weak pull-up brings an unconnected programmer/socket pin to VCC.
  // A fitted shunt holds it at 4.096 V even with the pull-up enabled.
  PORTB |= scl;
  delay(2);
  meterCount = readChannel(1);
  bool shuntPresent = isShuntReading(meterCount);
  if (shuntPresent && (!calibrationValue || calibrationType == shuntTag)) {
    calibrationValue = calibrate();
  }
  PORTB &= ~scl;  // Restore the open-drain port latch before any I2C writes.
  if (shuntPresent && calibrationValue) indicateCalibrationSaved();
  if (!calibrationValue) setScreen(REF_ERROR);
  nimh = !(PINB & _BV(PB1));
  lastOledAttempt = millis() - 500UL;
}

void loop() {
  bool selectedNimh = !(PINB & _BV(PB1));
  if (nimh != selectedNimh) {
    nimh = selectedNimh;
    dirty = true;
  }
  if (calibrationValue) pollCell();
  updateOled();
  if (!calibrationValue) reportCalibrationFault();
  delay(12);
}
