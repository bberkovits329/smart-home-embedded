#include "uart_cmd.h"
#include "config.h"

static char    s_buf[UART_BUF_LEN];
static uint8_t s_len = 0;
static bool    s_overflow = false;

static CmdType parse(const char *line) {
  if (strcmp(line, "STATUS")  == 0) return CMD_STATUS;
  if (strcmp(line, "LOGOUT")  == 0) return CMD_LOGOUT;
  if (strcmp(line, "FAULT")   == 0) return CMD_FAULT;
  if (strcmp(line, "RECOVER") == 0) return CMD_RECOVER;
  return CMD_INVALID;
}

void uart_init(void) {
  Serial.begin(UART_BAUD);
}

CmdType uart_poll(void) {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      CmdType result;
      if (s_overflow) {
        result = CMD_TOO_LONG;
      } else if (s_len == 0) {
        continue;                         /* empty line: ignore */
      } else {
        s_buf[s_len] = '\0';
        result = parse(s_buf);
      }
      s_len = 0;
      s_overflow = false;
      return result;
    }
    if (s_len < UART_BUF_LEN - 1) {
      s_buf[s_len++] = (char)toupper(c);  /* bounded buffer */
    } else {
      s_overflow = true;                  /* drop the rest until '\n' */
    }
  }
  return CMD_NONE;
}

void uart_msg(const __FlashStringHelper *msg) {
  Serial.println(msg);
}

void uart_msgWithName(const __FlashStringHelper *prefix, const char *name) {
  Serial.print(prefix);
  Serial.println(name);
}

void uart_timing(const __FlashStringHelper *label, unsigned long us) {
  Serial.print(label);
  Serial.print('=');
  Serial.println(us);
}

void uart_timingVsTarget(const __FlashStringHelper *label, unsigned long us,
                         unsigned long targetUs) {
  Serial.print(label);
  Serial.print('=');
  Serial.print(us);
  Serial.println(us <= targetUs ? F(" OK") : F(" SLOW"));
}

void uart_status(const char *state, const char *user, int tempC, bool ventOpen, bool fault) {
  Serial.print(F("STATE="));  Serial.print(state);
  Serial.print(F(" USER="));  Serial.print(user);
  Serial.print(F(" TEMP="));  Serial.print(tempC);
  Serial.print(F(" VENT="));  Serial.print(ventOpen ? F("OPEN") : F("SHUT"));
  Serial.print(F(" FAULT=")); Serial.println(fault ? 1 : 0);
}