#ifndef HAL_H
#define HAL_H
#include <Arduino.h>

/* Hardware abstraction layer: the ONLY place that touches pins/peripherals */
void     hal_init(void);
void     hal_buttonAttach(void (*isr)(void));
char     hal_keypadGet(void);                 /* 0 when no key pressed   */
uint16_t hal_tempRaw(void);                   /* ADC 0..1023             */
float    hal_rawToCelsius(uint16_t raw);
void     hal_rgbSet(uint8_t r, uint8_t g, uint8_t b);   /* PWM           */
void     hal_ventSet(bool open);                        /* servo         */
void     hal_buzzerSet(bool on);                        /* PORTB bit     */
void     hal_lcdPrint(uint8_t row, const char *text);   /* only if changed */

#endif