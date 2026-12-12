#ifndef USERS_H
#define USERS_H
#include <Arduino.h>

typedef struct {
  const char *name;
  const char *pin;          /* PIN_LEN digits */
  uint8_t r, g, b;          /* personal light color */
  int8_t  tempThreshold;    /* vent opens above this temperature (C) */
} UserProfile;

int8_t             users_findByPin(const char *pin);   /* index or -1 */
const UserProfile *users_get(int8_t idx);              /* NULL if bad idx */

#endif
