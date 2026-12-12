#include "users.h"

static const UserProfile s_users[] = {
  {"Dana", "1234",   0,   0, 255, 24},
  {"Noa",  "5678",   0, 255,   0, 27}
};
static const int8_t USER_COUNT = sizeof(s_users) / sizeof(s_users[0]);

int8_t users_findByPin(const char *pin) {
  if (pin == NULL) return -1;
  for (int8_t i = 0; i < USER_COUNT; i++) {
    if (strcmp(pin, s_users[i].pin) == 0) return i;
  }
  return -1;
}

const UserProfile *users_get(int8_t idx) {
  if (idx < 0 || idx >= USER_COUNT) return NULL;
  return &s_users[idx];
}
