#include "hal.h"
#include "config.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <Keypad.h>

static LiquidCrystal_I2C s_lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);
static Servo s_ventServo;

static char s_keys[4][4] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};
static byte s_rowPins[4] = KEYPAD_ROWS_INIT;
static byte s_colPins[4] = KEYPAD_COLS_INIT;
static Keypad s_keypad = Keypad(makeKeymap(s_keys), s_rowPins, s_colPins, 4, 4);

/* Cache of what is currently on the LCD: we write only when text changes */
static char s_lcdCache[LCD_ROWS][LCD_COLS + 1];

void hal_init(void) {
  pinMode(PIN_RGB_R, OUTPUT);
  pinMode(PIN_RGB_G, OUTPUT);
  pinMode(PIN_RGB_B, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  /* Buzzer: direct register access. D10 is bit 2 of port B.
     DDRB bit = 1 -> pin is output; PORTB bit = 1 -> pin drives HIGH. */
  DDRB  |= (1 << BUZZER_BIT);
  PORTB &= ~(1 << BUZZER_BIT);

  s_ventServo.attach(PIN_SERVO);
  s_ventServo.write(VENT_CLOSED_ANGLE);

  memset(s_lcdCache, 0, sizeof(s_lcdCache));
  s_lcd.init();
  s_lcd.backlight();
}

void hal_buttonAttach(void (*isr)(void)) {
  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), isr, FALLING);
}

char hal_keypadGet(void) {
  return s_keypad.getKey();      /* non-blocking, returns NO_KEY (0) */
}

uint16_t hal_tempRaw(void) {
  return analogRead(PIN_TEMP);
}

float hal_rawToCelsius(uint16_t raw) {
  /* Beta-parameter equation; caller guarantees 0 < raw < 1023 */
  return 1.0 / (log(1.0 / (1023.0 / raw - 1.0)) / THERMISTOR_BETA + 1.0 / 298.15) - 273.15;
}

void hal_rgbSet(uint8_t r, uint8_t g, uint8_t b) {
  analogWrite(PIN_RGB_R, r);
  analogWrite(PIN_RGB_G, g);
  analogWrite(PIN_RGB_B, b);
}

void hal_ventSet(bool open) {
  s_ventServo.write(open ? VENT_OPEN_ANGLE : VENT_CLOSED_ANGLE);
}

void hal_buzzerSet(bool on) {
  if (on) PORTB |=  (1 << BUZZER_BIT);
  else    PORTB &= ~(1 << BUZZER_BIT);
}

void hal_lcdPrint(uint8_t row, const char *text) {
  if (row >= LCD_ROWS) return;
  char line[LCD_COLS + 1];
  snprintf(line, sizeof(line), "%-16s", text);   /* pad / truncate to 16 */
  if (strcmp(line, s_lcdCache[row]) == 0) return; /* unchanged: skip I2C  */
  strcpy(s_lcdCache[row], line);
  s_lcd.setCursor(0, row);
  s_lcd.print(line);
}
