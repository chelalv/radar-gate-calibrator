
#include "wifi.h"
#include "log.h"

// Set these to your desired credentials.
const char *ap_ssid = "alarm";
const char *ap_password = "12345678";

// 初始化NTP，setup里面调用一次
void initNtp()
{
  configTime(8 * 3600, 0, "pool.ntp.org", "ntp.aliyun.com");
}

void wifi_event_handler(WiFiEvent_t event_id, WiFiEventInfo_t info)
{
    switch(event_id){
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED :
        {
            uint8_t *m = info.wifi_ap_staconnected.mac;
            log_print("[AP] STA connected    MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                       m[0], m[1], m[2], m[3], m[4], m[5]);
        }
            break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED :
        {
            uint8_t *m = info.wifi_ap_stadisconnected.mac;
            log_print("[AP] STA disconnected MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                       m[0], m[1], m[2], m[3], m[4], m[5]);
        }
            break;
        default:
            break;
    }
}

void wifi_setup()
{
    WiFi.onEvent(wifi_event_handler);
    WiFi.mode(WIFI_AP);
    WiFi.setAutoReconnect(true);
    IPAddress ap_ip(192, 168, 31, 1);
    IPAddress ap_gateway(192, 168, 31, 1);
    IPAddress ap_subnet(255, 255, 255, 0);
    WiFi.softAPConfig(ap_ip, ap_gateway, ap_subnet);
    WiFi.softAP(ap_ssid, ap_password);
    log_print("AP IP: %s\n", WiFi.softAPIP().toString().c_str());
}