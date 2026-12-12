#ifndef CONFIG_H
#define CONFIG_H
#include <Arduino.h>

/* ================= Pins (Arduino Uno) ================= */
#define PIN_BUTTON   2    /* INT0 - logout button, INPUT_PULLUP          */
#define PIN_RGB_R    3    /* PWM (Timer2)                                */
#define PIN_RGB_G    5    /* PWM (Timer0)                                */
#define PIN_RGB_B    6    /* PWM (Timer0)                                */
#define PIN_SERVO    9    /* vent servo (Servo library, Timer1)          */
#define PIN_BUZZER   10   /* = PB2, driven directly via DDRB / PORTB     */
#define PIN_TEMP     A0   /* thermistor voltage divider, ADC channel 0   */
/* LCD I2C: SDA = A4, SCL = A5 (fixed by the Uno hardware / Wire)        */
#define BUZZER_BIT   PB2

#define KEYPAD_ROWS_INIT {4, 7, 8, 11}
#define KEYPAD_COLS_INIT {12, 13, A1, A2}

/* ================= LCD ================= */
#define LCD_I2C_ADDR 0x27
#define LCD_COLS     16
#define LCD_ROWS     2

/* ================= Login / lockout ================= */
#define PIN_LEN             4
#define MAX_WRONG_ATTEMPTS  3
#define LOCKOUT_MS          30000UL

/* ================= Scheduler periods (ms) ================= */
#define KEYPAD_PERIOD_MS    20UL
#define SENSOR_PERIOD_MS    1000UL
#define LCD_PERIOD_MS       500UL
#define REPORT_PERIOD_MS    5000UL
#define DEBOUNCE_MS         50UL

/* ================= Thermistor / fault detection ================= */
#define THERMISTOR_BETA     3950.0
#define ADC_MIN_VALID       5      /* raw below this  = sensor fault   */
#define ADC_MAX_VALID       1018   /* raw above this  = sensor fault   */
#define FAULT_DETECT_COUNT  3      /* consecutive bad samples -> fault */
#define FAULT_CLEAR_COUNT   3      /* consecutive good samples -> ok   */

/* ================= Vent servo ================= */
#define VENT_CLOSED_ANGLE   0
#define VENT_OPEN_ANGLE     90
#define VENT_HYSTERESIS_C   1

/* ================= LED colors ================= */
#define LOCKED_R  40
#define LOCKED_G  0
#define LOCKED_B  0

/* ================= UART ================= */
#define UART_BAUD     115200
#define UART_BUF_LEN  16

/* ================= Response-time target ================= */
#define RESP_BTN_TARGET_US  100000UL   /* button press -> LOCKED, 100 ms */

#endif
