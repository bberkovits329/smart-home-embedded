#ifndef UART_CMD_H
#define UART_CMD_H
#include <Arduino.h>

typedef enum {
  CMD_NONE,        /* no complete line yet          */
  CMD_STATUS,
  CMD_LOGOUT,
  CMD_FAULT,       /* test only: inject sensor fault */
  CMD_RECOVER,     /* test only: remove injected fault */
  CMD_INVALID,     /* unknown command               */
  CMD_TOO_LONG     /* line longer than UART_BUF_LEN */
} CmdType;

void    uart_init(void);
CmdType uart_poll(void);   /* non-blocking; returns a command once '\n' arrives */

/* ---- Output helpers: all UART printing lives in this module ---- */
void uart_msg(const __FlashStringHelper *msg);                              /* one line      */
void uart_msgWithName(const __FlashStringHelper *prefix, const char *name); /* "prefix name" */
void uart_timing(const __FlashStringHelper *label, unsigned long us);       /* "label=123"   */
void uart_timingVsTarget(const __FlashStringHelper *label, unsigned long us,
                         unsigned long targetUs);                           /* "label=123 OK|SLOW" */
void uart_status(const char *state, const char *user, int tempC, bool ventOpen, bool fault);

#endif
