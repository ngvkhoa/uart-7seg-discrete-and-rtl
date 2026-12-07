/**
 * @file    at28c16_programmer.ino
 * @brief   512-Byte 7-Segment Hex LUT Programmer for AT28C16 Parallel EEPROM
 * @project uart-7seg-discrete-and-rtl
 *
 * @details
 * Programs a 512-byte Look-Up Table (LUT) into an AT28C16 EEPROM (A0..A8, I/O0..I/O6)
 * for a Common-Cathode 2-digit Hexadecimal 7-segment display driver:
 *   - Page 0 (A8 = 0, 0x000..0x0FF): Lower Hex nibble -> Right digit (7S_2)
 *   - Page 1 (A8 = 1, 0x100..0x1FF): Upper Hex nibble -> Left digit  (7S_1)
 *
 * Hardware Timing & Power-On Alignment:
 *   1. Power-On Default ("00"): Pre-fills all 512 addresses with '0' (0x3F) so the
 *      uninitialized 74HC574 latch state (0xFF) displays "00" on power-up.
 *   2. 1-Bit Left-Shift Mapping (b << 1): Compensates for early 74HC574 latching on
 *      the PCB, where [D6..D0, Start=0] is captured onto A7..A0. Every 7-bit ASCII
 *      character (0x00..0x7E) maps deterministically to even address (b << 1).
 *
 * Wiring (Arduino Nano/Uno <-> AT28C16 DIP-24):
 *   - D2..D9  -> A0..A7 (Pins 8..1)
 *   - D10     -> A8     (Pin 23)
 *   - D11     -> WE#    (Pin 21, Active-LOW)
 *   - D12     -> OE#    (Pin 20, Active-LOW)
 *   - D13     -> I/O0   (Pin 9,  SEG_A)
 *   - A0..A5  -> I/O1..I/O6 (Pins 10..11, 13..16, SEG_B..SEG_G)
 *   - 5V      -> VCC    (Pin 24)
 *   - GND     -> GND, CE#, A9, A10 (Pins 12, 18, 22, 19)
 */

#include <Arduino.h>

// Pin definitions
constexpr uint8_t ADDR_PINS[9] = {2, 3, 4, 5, 6, 7, 8, 9, 10}; // A0..A8
constexpr uint8_t DATA_PINS[7] = {13, A0, A1, A2, A3, A4, A5}; // I/O0..I/O6 (SEG_A..SEG_G)
constexpr uint8_t PIN_WE_N     = 11;                           // Write Enable (Active-LOW)
constexpr uint8_t PIN_OE_N     = 12;                           // Output Enable (Active-LOW)

// Memory geometry
constexpr uint16_t LUT_SIZE       = 512;  // 2 pages x 256 bytes (A0..A8)
constexpr uint8_t  MAX_ASCII_CHAR = 0x7E; // 0x00..0x7E mapped; 0x7F reserved for "00" idle

// Common-Cathode 7-segment Hex font (bit0 = SEG_A .. bit6 = SEG_G, 1 = ON)
constexpr uint8_t HEX_LUT[16] = {
  0x3F, 0x06, 0x5B, 0x4F, // 0, 1, 2, 3
  0x66, 0x6D, 0x7D, 0x07, // 4, 5, 6, 7
  0x7F, 0x6F, 0x77, 0x7C, // 8, 9, A, b
  0x39, 0x5E, 0x79, 0x71  // C, d, E, F
};

/**
 * @brief Drives the 9-bit address bus (A0..A8).
 */
void setAddress(uint16_t addr) {
  for (uint8_t bit = 0; bit < 9; bit++) {
    digitalWrite(ADDR_PINS[bit], (addr >> bit) & 0x01);
  }
}

/**
 * @brief Configures data bus GPIO direction (INPUT for read, OUTPUT for write).
 */
void setDataBusDirection(uint8_t mode) {
  for (uint8_t bit = 0; bit < 7; bit++) {
    pinMode(DATA_PINS[bit], mode);
  }
}

/**
 * @brief Writes a single byte to the specified 9-bit EEPROM address.
 */
void writeByte(uint16_t addr, uint8_t data) {
  digitalWrite(PIN_OE_N, HIGH);
  digitalWrite(PIN_WE_N, HIGH);
  setDataBusDirection(OUTPUT);

  setAddress(addr);
  for (uint8_t bit = 0; bit < 7; bit++) {
    digitalWrite(DATA_PINS[bit], (data >> bit) & 0x01);
  }

  // Pulse WE# LOW (min 100 ns per AT28C16 datasheet; 2 us margin)
  digitalWrite(PIN_WE_N, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_WE_N, HIGH);

  // Wait for internal self-timed byte write cycle (t_WC max = 10 ms)
  delay(10);
}

/**
 * @brief Reads a single byte from the specified 9-bit EEPROM address.
 */
uint8_t readByte(uint16_t addr) {
  setDataBusDirection(INPUT);
  digitalWrite(PIN_WE_N, HIGH);
  setAddress(addr);

  digitalWrite(PIN_OE_N, LOW);
  delayMicroseconds(2);

  uint8_t value = 0;
  for (uint8_t bit = 0; bit < 7; bit++) {
    if (digitalRead(DATA_PINS[bit]) == HIGH) {
      value |= (1 << bit);
    }
  }

  digitalWrite(PIN_OE_N, HIGH);
  return value;
}

/**
 * @brief Returns the expected LUT byte for any address in 0x000..0x1FF.
 */
uint8_t getExpectedByte(uint16_t addr) {
  const uint8_t low_addr       = addr & 0xFF;
  const bool    is_upper_digit = (addr & 0x100) != 0;

  // Even addresses corresponding to ASCII 0x00..0x7E hold decoded Hex nibbles
  if (((low_addr & 0x01) == 0) && ((low_addr >> 1) <= MAX_ASCII_CHAR)) {
    const uint8_t ascii_val = low_addr >> 1;
    const uint8_t nibble    = is_upper_digit ? ((ascii_val >> 4) & 0x0F)
                                             : (ascii_val & 0x0F);
    return HEX_LUT[nibble];
  }

  // All remaining addresses (including power-on default 0xFF) display '0' ("00")
  return HEX_LUT[0];
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    ; // Wait for USB serial connection
  }

  pinMode(PIN_WE_N, OUTPUT);
  pinMode(PIN_OE_N, OUTPUT);
  digitalWrite(PIN_WE_N, HIGH);
  digitalWrite(PIN_OE_N, HIGH);

  for (uint8_t bit = 0; bit < 9; bit++) {
    pinMode(ADDR_PINS[bit], OUTPUT);
  }

  Serial.println(F("[INFO] Programming AT28C16 512-byte 7-segment LUT..."));

  // Step 1: Fill entire 512-byte space with '0' (0x3F) for clean "00" power-on state
  for (uint16_t addr = 0; addr < LUT_SIZE; addr++) {
    writeByte(addr, HEX_LUT[0]);
  }

  // Step 2: Program 1-bit left-shifted ASCII lookup entries (0x00..0x7E)
  for (uint16_t ch = 0; ch <= MAX_ASCII_CHAR; ch++) {
    const uint16_t shifted_addr = ch << 1;
    writeByte(shifted_addr, HEX_LUT[ch & 0x0F]);              // Page 0 (A8 = 0): Right digit
    writeByte(0x100 | shifted_addr, HEX_LUT[(ch >> 4) & 0x0F]); // Page 1 (A8 = 1): Left digit
  }

  // Step 3: Full 512-byte read-back verification
  Serial.println(F("[INFO] Verifying all 512 bytes..."));
  uint16_t error_count = 0;

  for (uint16_t addr = 0; addr < LUT_SIZE; addr++) {
    const uint8_t expected = getExpectedByte(addr);
    const uint8_t actual   = readByte(addr);

    if (actual != expected) {
      error_count++;
      Serial.print(F("[ERR ] Addr 0x"));
      Serial.print(addr, HEX);
      Serial.print(F(": expected 0x"));
      Serial.print(expected, HEX);
      Serial.print(F(", read 0x"));
      Serial.println(actual, HEX);
    }
  }

  if (error_count == 0) {
    Serial.println(F("[PASS] Verification complete: 512/512 bytes matched."));
    Serial.print(F("[TEST] Power-on (0xFF) -> Left: 0x"));
    Serial.print(readByte(0x1FF), HEX);
    Serial.print(F(", Right: 0x"));
    Serial.print(readByte(0x0FF), HEX);
    Serial.println(F(" (Displays '00')"));

    Serial.print(F("[TEST] ASCII 'A' (0x82) -> Left: 0x"));
    Serial.print(readByte(0x182), HEX);
    Serial.print(F(", Right: 0x"));
    Serial.print(readByte(0x082), HEX);
    Serial.println(F(" (Displays '41')"));
  } else {
    Serial.print(F("[FAIL] Verification failed with "));
    Serial.print(error_count);
    Serial.println(F(" byte mismatch(es). Check breadboard wiring."));
  }
}

void loop() {
  // Idle after programming
}