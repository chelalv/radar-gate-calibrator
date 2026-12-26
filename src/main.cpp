#include <Arduino.h>
#include "log.h"
#include "wifi.h"
#include "rd03.h"
#include "web.h"

#define LOOP_DELAY_MS                    1000UL

void setup() {
  log_setup();
  delay(200);
  log_print("radar-gate-calibrator started");
  wifi_setup();
  rd03_setup();
  web_setup();
}

void loop() {
  delay(LOOP_DELAY_MS);
}