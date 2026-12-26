
#include "log.h"
#include "web.h"
#include "rd03.h"
#include "html.h"

WebServer server(80);

void handle_refresh() {
    String json = rd03_get_data();
    json.remove(json.length() - 1);   // 去掉末尾 }
    json += ",";
    json += "\"ready\":" + String(rd03_param_cache.param_ready ? "true" : "false") + ",";
    json += "\"reading_index\":" + String(rd03_param_cache.param_reading_index) + ",";
    json += "\"enter_ok\":" + String(rd03_param_cache.enter_ok ? "true" : "false") + ",";
    json += "\"exit_ok\":" + String(rd03_param_cache.exit_ok ? "true" : "false") + ",";
    json += "\"version\":\"" + String(rd03_param_cache.version) + "\"";
    json += ",\"auto_gen_done\":" + String(rd03_param_cache.auto_gen_done ? "true" : "false");
    json += ",\"write_done\":" + String(rd03_param_cache.write_done ? "true" : "false");
    // 只有读完了才带完整参数
    if (rd03_param_cache.param_ready) {
        json += ",";
        json += "\"max_dist\":" + String((int)rd03_param_cache.max_dist) + ",";
        json += "\"min_dist\":" + String((int)rd03_param_cache.min_dist) + ",";
        json += "\"disappear\":" + String((int)rd03_param_cache.disappear) + ",";
        auto gate_array = [](const float *arr, int n) -> String {
            String s = "[";
            for (int i = 0; i < n; i++) {
                if (i > 0) s += ",";
                s += String(arr[i], 2);
            }
            s += "]";
            return s;
        };
        json += "\"trigger\":" + gate_array(rd03_param_cache.trigger, RD03_GATE_COUNT) + ",";
        json += "\"hold\":" + gate_array(rd03_param_cache.hold, RD03_GATE_COUNT) + ",";
        json += "\"micro\":" + gate_array(rd03_param_cache.micro, RD03_GATE_COUNT);
    }
    json += "}";
    server.send(200, "application/json", json);
}

void handle_enter() 
{
    rd03_send(RD03_ENTER_CFG, sizeof(RD03_ENTER_CFG));
    server.send(200, "text/plain", "OK");
}

void handle_exit() 
{
    rd03_send(RD03_EXIT_CFG, sizeof(RD03_EXIT_CFG));
    server.send(200, "text/plain", "OK");
}
void handle_param_start() {
    rd03_param_start();
    server.send(200, "application/json", "{\"ok\":true}");
}
void handle_auto_gen_start() {
    log_print("[WEB] auto gen start requested\n");
    rd03_auto_gen_start();
    server.send(200, "application/json", "{\"ok\":true}");
}

void handle_write_param_start() {
    // 前端 POST body: {"minDist":10,"maxDist":50,"disappearDelay":5}
    String body = server.arg("plain");
    log_print("[WEB] write_param body: %s\n", body.c_str());
    String dbg_line = "[WEB] write_param body: " + body + "\n";

    int min_cm = 0, max_cm = 0, disappear_s = 0;
    // 简单解析 JSON（ESP32 上不引 ArduinoJson，手动提取）
    sscanf(body.c_str(), "{\"minDist\":%d,\"maxDist\":%d,\"disappearDelay\":%d}",
           &min_cm, &max_cm, &disappear_s);

    // 单位转换：厘米 → 距离门个数（1 门 = 10cm = 0.1m）
    uint32_t min_gates = min_cm;
    uint32_t max_gates = max_cm;

    rd03_param_cache.min_dist = min_gates;
    rd03_param_cache.max_dist = max_gates;
    rd03_param_cache.disappear = (uint32_t)disappear_s;

    log_print("[WEB] write: min=%dcm(%dgates) max=%dcm(%dgates) disappear=%ds\n",
              min_cm, min_gates, max_cm, max_gates, disappear_s);

    rd03_write_param_start();
    server.send(200, "application/json", "{\"ok\":true}");
}

static bool ack_ok_2b(const String &p) {
    return p.length() >= 2 && (uint8_t)p[0] == 0 && (uint8_t)p[1] == 0;
}

void web_task(void *arg)
{
    while (true) {
        server.handleClient();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void web_setup() {
    server.on("/",     HTTP_GET, handle_root);
    server.on("/refresh",   HTTP_GET, handle_refresh);
    server.on("/enter", HTTP_GET, handle_enter);
    server.on("/exit",  HTTP_GET, handle_exit);
    server.on("/param_start", HTTP_GET, handle_param_start);
    server.on("/auto_gen_start", HTTP_GET, handle_auto_gen_start);
    server.on("/write_param_start", HTTP_POST, handle_write_param_start);
    server.begin();
    log_print("WebServer started\n");
    xTaskCreatePinnedToCore(web_task, "web_task", 4096, nullptr, 2, nullptr, 1);
    log_print("[RTOS] web_task started on CPU1\n");
}
