
#ifndef __WIFI_H__
#define __WIFI_H__

#include <Arduino.h>
#include <WiFiMulti.h>      /* 需要开发板存储多个wifi网络连接信息时,可用WiFiMulti库实现 */
#include <Wire.h>
#include <WiFi.h>

#define     WIFI_RETRY_CONN_DELAY     1000UL   /* wifi连接失败后，重试连接的间隔时间 */
#define     WIFI_RETRY_CONN_CNT       3       /* wifi连接失败后，重试连接的次数 */
#define  WIFI_SSID     "tpalarm"   /* 要连接网络名称 */
#define  WIFI_PW "joel18688727650"   /* 要连接网络密码 */

void wifi_setup();
bool wifi_sta_is_connected();


#endif