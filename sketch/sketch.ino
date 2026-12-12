/*
 * Smart Home - personalized profiles by PIN
 * States: LOCKED -> ACTIVE_USER -> LOCKED, and LOCKED -> LOCKOUT -> LOCKED
 */
#include <Arduino.h>
#include "config.h"
#include "hal.h"
#include "users.h"
#include "uart_cmd.h"

typedef enum { STATE_LOCKED, STATE_ACTIVE_USER, STATE_LOCKOUT } SystemState;

/* Status flags packed in one byte (bit operations) */
#define FLAG_VENT_OPEN     (1 << 0)
#define FLAG_FAULT_INJECT  (1 << 1)   /* test: force a bad sensor reading */
#define FLAG_SENSOR_FAULT  (1 << 2)

static SystemState   g_state = STATE_LOCKED;
static uint8_t       g_flags = 0;
static int8_t        g_user = -1;
static char          g_pinBuf[PIN_LEN + 1];
static uint8_t       g_pinLen = 0;
static uint8_t       g_wrongAttempts = 0;
static unsigned long g_lockoutStartMs = 0;
static float         g_tempC = 0.0;
static uint8_t       g_badCount = 0;
static uint8_t       g_goodCount = 0;

/* ---- data shared between ISR and main loop ---- */
static volatile bool          g_buttonPressed = false;
static volatile unsigned long g_buttonUs = 0;     /* 4 bytes: NOT atomic */
static volatile unsigned long g_lastIsrMs = 0;

static void buttonIsr(void) {                      /* short: flag + timestamp */
  unsigned long now = millis();
  if (now - g_lastIsrMs > DEBOUNCE_MS) {
    g_lastIsrMs = now;
    g_buttonUs = micros();
    g_buttonPressed = true;
  }
}

/* ---- scheduler ---- */
static unsigned long tKeypad = 0, tSensor = 0, tLcd = 0, tReport = 0;

static bool due(unsigned long &last, unsigned long period) {
  unsigned long now = millis();
  if (now - last >= period) { last = now; return true; }
  return false;
}

/* ---- helpers ---- */
static const char *stateName(void) {
  switch (g_state) {
    case STATE_LOCKED:      return "LOCKED";
    case STATE_ACTIVE_USER: return "ACTIVE_USER";
    default:                return "LOCKOUT";
  }
}

static void clearPin(void) {
  g_pinLen = 0;
  g_pinBuf[0] = '\0';
}

static void render(void) {
  char l0[LCD_COLS + 1];
  char l1[LCD_COLS + 1];
  l0[0] = l1[0] = '\0';

  switch (g_state) {
    case STATE_LOCKED:
      if (g_wrongAttempts > 0) snprintf(l0, sizeof(l0), "Wrong PIN %d/%d", g_wrongAttempts, MAX_WRONG_ATTEMPTS);
      else                     snprintf(l0, sizeof(l0), "Enter PIN:");
      for (uint8_t i = 0; i < g_pinLen && i < LCD_COLS; i++) l1[i] = '*';
      l1[g_pinLen] = '\0';
      break;

    case STATE_ACTIVE_USER: {
      const UserProfile *u = users_get(g_user);
      snprintf(l0, sizeof(l0), "User: %s", u ? u->name : "?");
      if (g_flags & FLAG_SENSOR_FAULT) {
        snprintf(l1, sizeof(l1), "SENSOR FAULT");
      } else {
        snprintf(l1, sizeof(l1), "T:%dC Vent:%s", (int)round(g_tempC),
                 (g_flags & FLAG_VENT_OPEN) ? "OPEN" : "SHUT");
      }
      break;
    }

    case STATE_LOCKOUT: {
      unsigned long elapsed = millis() - g_lockoutStartMs;
      unsigned long left = (elapsed >= LOCKOUT_MS) ? 0 : (LOCKOUT_MS - elapsed + 999UL) / 1000UL;
      snprintf(l0, sizeof(l0), "LOCKED OUT");
      snprintf(l1, sizeof(l1), "Wait %lus", left);
      break;
    }
  }
  hal_lcdPrint(0, l0);
  hal_lcdPrint(1, l1);
}

static void setVent(bool open) {
  bool isOpen = (g_flags & FLAG_VENT_OPEN) != 0;
  if (open == isOpen) return;                 /* avoid useless servo writes */
  if (open) g_flags |= FLAG_VENT_OPEN;
  else      g_flags &= ~FLAG_VENT_OPEN;
  hal_ventSet(open);
}

static void applyVent(void) {
  if (g_state != STATE_ACTIVE_USER || (g_flags & FLAG_SENSOR_FAULT)) {
    setVent(false);                           /* safe position */
    return;
  }
  const UserProfile *u = users_get(g_user);
  if (u == NULL) { setVent(false); return; }
  if (!(g_flags & FLAG_VENT_OPEN) && g_tempC > u->tempThreshold) {
    setVent(true);
  } else if ((g_flags & FLAG_VENT_OPEN) && g_tempC < (u->tempThreshold - VENT_HYSTERESIS_C)) {
    setVent(false);
  }
}

static void applyProfileColor(void) {
  const UserProfile *u = users_get(g_user);
  if (u) hal_rgbSet(u->r, u->g, u->b);
}

/* ---- state transitions ---- */
static void enterLocked(void) {
  g_state = STATE_LOCKED;
  g_user = -1;
  clearPin();
  setVent(false);
  hal_buzzerSet(false);
  hal_rgbSet(LOCKED_R, LOCKED_G, LOCKED_B);
  render();
}

static void enterActive(int8_t idx) {
  g_state = STATE_ACTIVE_USER;
  g_user = idx;
  g_wrongAttempts = 0;
  clearPin();
  applyProfileColor();
  applyVent();
  render();
}

static void enterLockout(void) {
  g_state = STATE_LOCKOUT;
  g_lockoutStartMs = millis();
  clearPin();
  hal_rgbSet(255, 0, 0);
  render();
  uart_msg(F("EVENT: LOCKOUT_START"));
}

/* ---- reporting ---- */
static void reportStatus(void) {
  const UserProfile *u = users_get(g_user);
  uart_status(stateName(), u ? u->name : "-", (int)round(g_tempC),
              (g_flags & FLAG_VENT_OPEN) != 0, (g_flags & FLAG_SENSOR_FAULT) != 0);
}

/* ---- tasks ---- */
static void checkPin(unsigned long t0) {
  int8_t idx = users_findByPin(g_pinBuf);
  clearPin();
  if (idx >= 0) {
    enterActive(idx);
    unsigned long dt = micros() - t0;          /* measure before printing */
    uart_msgWithName(F("EVENT: LOGIN "), users_get(idx)->name);
    uart_timing(F("RESP_PIN_US"), dt);
  } else {
    g_wrongAttempts++;
    uart_msg(F("EVENT: BAD_PIN"));
    if (g_wrongAttempts >= MAX_WRONG_ATTEMPTS) enterLockout();
    else render();
  }
}

static void taskKeypad(void) {
  char k = hal_keypadGet();
  if (k == 0) return;
  if (g_state != STATE_LOCKED) return;        /* keypad ignored otherwise */

  unsigned long t0 = micros();
  if (k == '*') {                             /* clear input */
    clearPin();
    render();
  } else if (k >= '0' && k <= '9') {          /* only digits accepted */
    if (g_pinLen < PIN_LEN) {
      g_pinBuf[g_pinLen++] = k;
      g_pinBuf[g_pinLen] = '\0';
    }
    if (g_pinLen == PIN_LEN) {
      checkPin(t0);
    } else {
      render();
    }
  }
  /* any other key: ignored */
}

static void taskSensor(void) {
  uint16_t raw = (g_flags & FLAG_FAULT_INJECT) ? 0 : hal_tempRaw();
  bool valid = (raw >= ADC_MIN_VALID && raw <= ADC_MAX_VALID);

  if (valid) {
    g_tempC = hal_rawToCelsius(raw);
    g_badCount = 0;
    if (g_flags & FLAG_SENSOR_FAULT) {
      g_goodCount++;
      if (g_goodCount >= FAULT_CLEAR_COUNT) {        /* recovery */
        g_flags &= ~FLAG_SENSOR_FAULT;
        g_goodCount = 0;
        uart_msg(F("INFO: TEMP_SENSOR_RECOVERED"));
        if (g_state == STATE_ACTIVE_USER) { applyProfileColor(); render(); }
      }
    }
  } else {
    g_goodCount = 0;
    if (!(g_flags & FLAG_SENSOR_FAULT)) {
      g_badCount++;
      if (g_badCount >= FAULT_DETECT_COUNT) {        /* detection */
        g_flags |= FLAG_SENSOR_FAULT;
        g_badCount = 0;
        setVent(false);
        uart_msg(F("FAULT: TEMP_SENSOR"));
        render();
      }
    }
  }
  applyVent();
}

static void taskLockout(void) {
  if (g_state == STATE_LOCKOUT && (millis() - g_lockoutStartMs) >= LOCKOUT_MS) {
    g_wrongAttempts = 0;
    uart_msg(F("EVENT: LOCKOUT_END"));
    enterLocked();
  }
}

static void taskButton(void) {
  bool pressed;
  unsigned long pressUs;
  noInterrupts();                       /* atomic copy of shared data */
  pressed = g_buttonPressed;
  pressUs = g_buttonUs;
  g_buttonPressed = false;
  interrupts();

  if (!pressed) return;
  if (g_state == STATE_ACTIVE_USER) {
    enterLocked();
    unsigned long dt = micros() - pressUs;     /* ISR -> LCD updated */
    uart_msg(F("EVENT: LOGOUT_BUTTON"));
    uart_timingVsTarget(F("RESP_BTN_US"), dt, RESP_BTN_TARGET_US);
  }
}

static void taskUart(void) {
  switch (uart_poll()) {
    case CMD_NONE:
      break;
    case CMD_STATUS:
      reportStatus();
      break;
    case CMD_LOGOUT:
      if (g_state == STATE_ACTIVE_USER) { enterLocked(); uart_msg(F("OK: LOGOUT")); }
      else uart_msg(F("ERR: not logged in"));
      break;
    case CMD_FAULT:
      g_flags |= FLAG_FAULT_INJECT;
      uart_msg(F("OK: FAULT_INJECTED"));
      break;
    case CMD_RECOVER:
      g_flags &= ~FLAG_FAULT_INJECT;
      uart_msg(F("OK: FAULT_REMOVED"));
      break;
    case CMD_TOO_LONG:
      uart_msg(F("ERR: line too long"));
      break;
    default:
      uart_msg(F("ERR: unknown command"));
      break;
  }
}

static void taskIndicators(void) {
  unsigned long now = millis();
  static bool blinkOn = false;
  if (g_state == STATE_LOCKOUT) {
    hal_buzzerSet((now % 1000UL) < 200UL);              /* short beep each second */
  } else if (g_state == STATE_ACTIVE_USER && (g_flags & FLAG_SENSOR_FAULT)) {
    bool on = (now % 500UL) < 250UL;                    /* red blink 2 Hz */
    if (on != blinkOn) { blinkOn = on; hal_rgbSet(on ? 255 : 0, 0, 0); }
  }
}

void setup(void) {
  uart_init();
  hal_init();
  hal_buttonAttach(buttonIsr);
  taskSensor();                          /* first reading before first render */
  enterLocked();
  unsigned long now = millis();
  tKeypad = tSensor = tLcd = tReport = now;
  uart_msg(F("INFO: SYSTEM_READY"));
}

void loop(void) {
  taskButton();                                          /* every loop */
  if (due(tKeypad, KEYPAD_PERIOD_MS))  taskKeypad();     /* 50 Hz */
  taskUart();                                            /* every loop */
  if (due(tSensor, SENSOR_PERIOD_MS))  taskSensor();     /* 1 Hz */
  taskLockout();
  taskIndicators();
  if (due(tLcd, LCD_PERIOD_MS))        render();         /* 2 Hz */
  if (due(tReport, REPORT_PERIOD_MS))  reportStatus();   /* every 5 s */
}
