

#ifndef RD03_WEB_H
#define RD03_WEB_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

extern WebServer server;

void handle_enter();
void handle_exit();
void handle_refresh();
void web_setup();
void web_loop();

#endif