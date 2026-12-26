

#ifndef LOG_H
#define LOG_H

#include <Arduino.h>
#include <freertos/ringbuf.h>

#define LOG_TX_PIN       43
#define LOG_RX_PIN        44
#define LOG_BAUD_RATE     115200
#define DEBUG_LOG_MAX     128

extern HardwareSerial LOG;

void log_setup();
void web_read_log(String &out);
void log_print(const char *fmt, ...);

#endif