// Firmware giả lập AT28C16 (LUT 512-byte LED 7 đoạn Cathode chung) trên Proteus
// Input:  D2..D7 = Q0..Q5 | D8..D9 = Q6..Q7 | D10 = SCAN_CLK (A8)
// Output: A0..A5 = SEG_A..SEG_F | D11 = SEG_G

const uint8_t HEX_LUT[16] = {
  0x3F, 0x06, 0x5B, 0x4F, // 0, 1, 2, 3
  0x66, 0x6D, 0x7D, 0x07, // 4, 5, 6, 7
  0x7F, 0x6F, 0x77, 0x7C, // 8, 9, A, b
  0x39, 0x5E, 0x79, 0x71  // C, d, E, F
};

void setup() {
  // Cấu hình D2..D7 (PD2..PD7) là INPUT
  DDRD &= ~0b11111100;

  // Cấu hình D8..D10 (PB0..PB2) là INPUT, D11 (PB3) là OUTPUT
  DDRB = (DDRB & ~0b00000111) | 0b00001000;

  // Cấu hình A0..A5 (PC0..PC5) là OUTPUT
  DDRC |= 0b00111111;
}

void loop() {
  // 1. Đọc đồng thời 8 bit dữ liệu từ 74HC574 (Q0..Q7)
  uint8_t latched_byte = (PIND >> 2) | ((PINB & 0x03) << 6);

  // 2. Kiểm tra chân D10 (PB2 = SCAN_CLK):
  //    SCAN_CLK = 1 -> Q1 dẫn (LED trái 7S_1) -> lấy 4 bit cao
  //    SCAN_CLK = 0 -> Q2 dẫn (LED phải 7S_2) -> lấy 4 bit thấp
  uint8_t nibble = (PINB & (1 << 2)) ? (latched_byte >> 4) : (latched_byte & 0x0F);

  // 3. Tra bảng mã 7 đoạn và xuất ra A0..A5 (SEG_A..F) + D11 (SEG_G)
  uint8_t seg = HEX_LUT[nibble];
  PORTC = (PORTC & 0xC0) | (seg & 0x3F);

  if (seg & 0x40) {
    PORTB |= (1 << 3);   // SEG_G = HIGH
  } else {
    PORTB &= ~(1 << 3);  // SEG_G = LOW
  }
}