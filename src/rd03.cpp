

#include "rd03.h"
#include "log.h"

HardwareSerial RD03(1);
String rx_buf = "";
rd03_param_cache_t rd03_param_cache = {.param_reading_index = -1, .auto_gen_start = false, .auto_gen_done = false};
static char gates_log[128];   // 移到静态区，不占栈
void rd03_loop();

/* 工具函数（纯字符串处理，不涉及串口）*/
// 缓冲转 "AA BB CC" 格式的十六进制字符串
String to_hex(const String &s) {
    String r = "";
    for (int i = 0; i < s.length(); i++) {
        if (i > 0) r += ' ';
        char h[4]; snprintf(h, 4, "%02X", (unsigned char)s[i]);
        r += h;
    }
    return r;
}

// 缓冲转可打印字符串：换行符保留，其余不可打印字节替换为 '.'
String to_printable(const String &s) {
    String r = "";
    for (int i = 0; i < s.length(); i++) {
        char c = s[i];
        if (c == '\r' || c == '\n' || (c >= 0x20 && c < 0x7F)) r += c;
        else r += '.';
    }
    return r;
}

// 缓冲做 JSON 字符串转义
String json_escape(const String &s) {
    String r = s;
    r.replace("\\", "\\\\");
    r.replace("\"", "\\\"");
    r.replace("\n", "\\n");
    r.replace("\r", "\\r");
    return r;
}

// S/N 整数 → dB（读取时用）
float snToDb(uint32_t sn) {
    if (sn == 0) return 0.0f;
    return 10.0f * log10f((float)sn);
}

// dB → S/N 整数（写入时用）
uint32_t dbToSn(float db) {
    return (uint32_t)roundf(powf(10.0f, db / 10.0f));
}

/* UART 底层读写（直接操作串口）*/
// ---- 发送一帧给 RD03（同时在 USB 串口打印 HEX）----
void rd03_send(const uint8_t *frame, size_t len) 
{
    // log_print("[TX] ");
    for (size_t i = 0; i < len; i++) {
        RD03.write(frame[i]);
        // log_print("%02X ", frame[i]);
    }
    // log_print("\n");
}

void rd03_clear_buf() {
    rx_buf = "";
}

/* 协议帧构造 / 解析 */
// 构造读参数帧：FD FC FB FA | 04 00 | 08 00 | param_id | 04 03 02 01
void rd03_build_read_param_frame(uint16_t param_id, uint8_t out[14]) {
    out[0]  = 0xFD; out[1]  = 0xFC; out[2]  = 0xFB; out[3]  = 0xFA;
    out[4]  = 0x04; out[5]  = 0x00;
    out[6]  = 0x08; out[7]  = 0x00;
    out[8]  = (uint8_t)(param_id & 0xFF);
    out[9]  = (uint8_t)((param_id >> 8) & 0xFF);
    out[10] = 0x04; out[11] = 0x03; out[12] = 0x02; out[13] = 0x01;
}


// 构造写参数帧：FD FC FB FA | 08 00 | 07 00 | param_id(2B小端) | value(4B小端) | 04 03 02 01
void rd03_build_write_param_frame(uint16_t param_id, uint32_t value, uint8_t out[18]) {
    out[0]  = 0xFD; out[1]  = 0xFC; out[2]  = 0xFB; out[3]  = 0xFA;
    out[4]  = 0x08; out[5]  = 0x00;
    out[6]  = 0x07; out[7]  = 0x00;
    out[8]  = (uint8_t)(param_id & 0xFF);
    out[9]  = (uint8_t)((param_id >> 8) & 0xFF);
    out[10] = (uint8_t)(value & 0xFF);
    out[11] = (uint8_t)((value >> 8) & 0xFF);
    out[12] = (uint8_t)((value >> 16) & 0xFF);
    out[13] = (uint8_t)((value >> 24) & 0xFF);
    out[14] = 0x04; out[15] = 0x03; out[16] = 0x02; out[17] = 0x01;
}

// 构造开始自动门限帧：FD FC FB FA | 08 00 | 09 00 | trigger(2B) | hold(2B) | micro(2B) | 04 03 02 01
// 系数是 10 倍放大值，如 RD03_AUTO_GEN_TRIGGER_COEF = 20 表示系数 2.0
void rd03_build_auto_gen_frame(uint16_t trigger_coef, uint16_t hold_coef, uint16_t micro_coef, uint8_t out[18]) {
    out[0]  = 0xFD; out[1]  = 0xFC; out[2]  = 0xFB; out[3]  = 0xFA;
    out[4]  = 0x08; out[5]  = 0x00;
    out[6]  = 0x09; out[7]  = 0x00;
    out[8]  = (uint8_t)(trigger_coef & 0xFF);
    out[9]  = (uint8_t)((trigger_coef >> 8) & 0xFF);
    out[10] = (uint8_t)(hold_coef & 0xFF);
    out[11] = (uint8_t)((hold_coef >> 8) & 0xFF);
    out[12] = (uint8_t)(micro_coef & 0xFF);
    out[13] = (uint8_t)((micro_coef >> 8) & 0xFF);
    out[14] = 0x04; out[15] = 0x03; out[16] = 0x02; out[17] = 0x01;
}

// 构造自动门限进度查询帧：FD FC FB FA | 02 00 | 0A 00 | 04 03 02 01
void rd03_build_gen_prog_frame(uint8_t out[12]) {
    out[0]  = 0xFD; out[1]  = 0xFC; out[2]  = 0xFB; out[3]  = 0xFA;
    out[4]  = 0x02; out[5]  = 0x00;
    out[6]  = 0x0A; out[7]  = 0x00;
    out[8]  = 0x04; out[9]  = 0x03; out[10] = 0x02; out[11] = 0x01;
}


// 构造上报自动门限干扰帧：FD FC FB FA | 02 00 | 14 00 | 04 03 02 01
void rd03_build_gen_interf_frame(uint8_t out[12]) {
    out[0]  = 0xFD; out[1]  = 0xFC; out[2]  = 0xFB; out[3]  = 0xFA;
    out[4]  = 0x02; out[5]  = 0x00;
    out[6]  = 0x14; out[7]  = 0x00;
    out[8]  = 0x04; out[9]  = 0x03; out[10] = 0x02; out[11] = 0x01;
}
/* payload 只包含有效数据，不包含cmd帧*/
bool rd03_find_ack(const uint8_t *cmd, String &out_payload) {
    const uint8_t *buf = (const uint8_t *)rx_buf.c_str();
    size_t n = rx_buf.length();
    for (size_t i = 0; i + 14 <= n; i++) {
        if (buf[i]   == 0xFD && buf[i+1] == 0xFC &&
            buf[i+2] == 0xFB && buf[i+3] == 0xFA &&
            buf[i+6] == cmd[0] && buf[i+7] == cmd[1]) {
            for (size_t j = i + 8; j + 4 <= n; j++) {
                if (buf[j]   == 0x04 && buf[j+1] == 0x03 &&
                    buf[j+2] == 0x02 && buf[j+3] == 0x01) {
                    out_payload = "";
                    for (size_t k = i + 8; k < j; k++) {
                        out_payload += (char)buf[k];
                    }
                    return true;
                }
            }
        }
    }
    return false;
}

// 内部：等待 ACK，期间持续调用rd03_loop读 UART
static bool _wait_ack(const uint8_t *cmd, String &payload, unsigned long timeout) {
    unsigned long start = millis();
    while ((millis() - start) < timeout) {
        rd03_loop();
        if (rd03_find_ack(cmd, payload)) return true;
        delay(5);
    }
    return false;
}
// 发送读参数帧
static void rd03_send_read_param_frame(uint16_t param_id)
 {
    uint8_t frame[14];
    rd03_build_read_param_frame(param_id, frame);
    rd03_send(frame, 14);
}
// 从 ACK payload 中解析 4 字节参数值
static uint32_t _parse_param_val(const String &payload) {
    if (payload.length() < 6) return 0;
    return (uint32_t)(uint8_t)payload[2]
         | ((uint32_t)(uint8_t)payload[3] << 8)
         | ((uint32_t)(uint8_t)payload[4] << 16)
         | ((uint32_t)(uint8_t)payload[5] << 24);
}

String rd03_get_data() {
    String log;
    web_read_log(log);
    String json = "{\"hex\":\"" + json_escape(to_hex(rx_buf))
                + "\",\"str\":\"" + json_escape(to_printable(rx_buf) + log) + "\"}";
    return json;
}

/* 参数读取业务流程 */
// 内部：完整的参数读取流程（在 Serial Task 中执行）
static void _rd03_do_read_params() {
    rd03_param_cache.param_reading_index = 1;
    rd03_param_cache.param_ready = false;
    memset(rd03_param_cache.version, 0, sizeof(rd03_param_cache.version));

    String payload;

    // 1. enter cfg
    log_print("[INFO] param_start: enter cfg\n");
    rd03_clear_buf();
    rd03_send(RD03_ENTER_CFG, sizeof(RD03_ENTER_CFG));
    if (_wait_ack(RD03_ACK_ENTER_CFG, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        rd03_param_cache.enter_ok = true;
        log_print("[INFO] enter cfg OK\n");
    } else {
        rd03_param_cache.enter_ok = false;
        log_print("[WARN] enter cfg failed\n");
        rd03_param_cache.param_ready = true;  // 失败也标记完成
        return;
    }

    // 2. read version
    rd03_param_cache.param_reading_index = 2;
    rd03_clear_buf();
    rd03_send(RD03_READ_VERSION, sizeof(RD03_READ_VERSION));
    if (_wait_ack(RD03_ACK_READ_VERSION, payload, 500)
        && payload.length() >= 4 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        uint16_t ver_len = (uint8_t)payload[2] | ((uint8_t)payload[3] << 8);
        size_t n = (ver_len < 63) ? ver_len : 63;
        size_t avail = payload.length() - 4;
        if (n > avail) n = avail;
        for (size_t i = 0; i < n; i++) rd03_param_cache.version[i] = payload[4 + i];
        rd03_param_cache.version[n] = '\0';
        log_print("[INFO] version: %s\n", rd03_param_cache.version);
    }

    // 3. read simple params
    rd03_param_cache.param_reading_index = 3;
    rd03_clear_buf();
    rd03_send_read_param_frame(RD03_PARAM_MAX_DIST);
    if (_wait_ack(RD03_ACK_READ_PARAM, payload, 500)) {
        rd03_param_cache.max_dist = _parse_param_val(payload);
        log_print("[INFO] max_dist: %d\n", rd03_param_cache.max_dist);
    }

    rd03_clear_buf();
    rd03_send_read_param_frame(RD03_PARAM_MIN_DIST);
    if (_wait_ack(RD03_ACK_READ_PARAM, payload, 500)) {
        rd03_param_cache.min_dist = _parse_param_val(payload);
        log_print("[INFO] min_dist: %d\n", rd03_param_cache.min_dist);
    }

    rd03_clear_buf();
    rd03_send_read_param_frame(RD03_PARAM_DISAPPEAR_DELAY);
    if (_wait_ack(RD03_ACK_READ_PARAM, payload, 500)) {
        rd03_param_cache.disappear = _parse_param_val(payload);
        log_print("[INFO] disappear: %d\n", rd03_param_cache.disappear);
    }

    // 4. read trigger[16]
    rd03_param_cache.param_reading_index = 4;
    for (int i = 0; i < RD03_GATE_COUNT; i++) {
        rd03_clear_buf();
        rd03_send_read_param_frame(RD03_PARAM_TRIGGER_BASE + i);
        if (_wait_ack(RD03_ACK_READ_PARAM, payload, 500)) {
            rd03_param_cache.trigger[i] = snToDb(_parse_param_val(payload));
            log_print("[INFO] trigger[%d]: %.2f\n", i, rd03_param_cache.trigger[i]);
        }
    }

    // 5. read hold[16]
    rd03_param_cache.param_reading_index = 5;
    for (int i = 0; i < RD03_GATE_COUNT; i++) {
        rd03_clear_buf();
        rd03_send_read_param_frame(RD03_PARAM_HOLD_BASE + i);
        if (_wait_ack(RD03_ACK_READ_PARAM, payload, 500)) {
            rd03_param_cache.hold[i] = snToDb(_parse_param_val(payload));
            log_print("[INFO] hold[%d]: %.2f\n", i, rd03_param_cache.hold[i]);
        }
    }

    // 6. read micro[16]
    rd03_param_cache.param_reading_index = 6;
    for (int i = 0; i < RD03_GATE_COUNT; i++) {
        rd03_clear_buf();
        rd03_send_read_param_frame(RD03_PARAM_MICRO_BASE + i);
        if (_wait_ack(RD03_ACK_READ_PARAM, payload, 500)) {
            rd03_param_cache.micro[i] = snToDb(_parse_param_val(payload));
            log_print("[INFO] micro[%d]: %.2f\n", i, rd03_param_cache.micro[i]);
        }
    }

    // 7. exit cfg
    rd03_param_cache.param_reading_index = 7;
    rd03_clear_buf();
    rd03_send(RD03_EXIT_CFG, sizeof(RD03_EXIT_CFG));
    if (_wait_ack(RD03_ACK_EXIT_CFG, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        rd03_param_cache.exit_ok = true;
        log_print("[INFO] exit cfg OK\n");
    } else {
        rd03_param_cache.exit_ok = false;
        log_print("[WARN] exit cfg failed\n");
    }

    rd03_param_cache.param_ready = true;
    rd03_param_cache.param_reading_index = 8;
    log_print("[INFO] param_read done\n");
}


/* 自动门限生成业务流程 */
// 内部：完整的自动门限生成流程（在 Serial Task 中执行）
static void _rd03_do_auto_gen() {
    String payload;

    // 1. enter cfg
    log_print("[AUTO] step 1: enter cfg\n");
    rd03_clear_buf();
    rd03_send(RD03_ENTER_CFG, sizeof(RD03_ENTER_CFG));
    if (_wait_ack(RD03_ACK_ENTER_CFG, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[AUTO] enter cfg OK\n");
    }else{
        log_print("[AUTO] enter cfg FAILED, abort\n");
        rd03_param_cache.auto_gen_done = true;
        return;
    }

    // 2. 发送开始自动门限命令 0x09
    log_print("[AUTO] step 2: send auto gen start\n");
    rd03_clear_buf();
    uint8_t frame[18];
    rd03_build_auto_gen_frame(
        RD03_AUTO_GEN_TRIGGER_COEF,
        RD03_AUTO_GEN_HOLD_COEF,
        RD03_AUTO_GEN_MICRO_COEF,
        frame);
    rd03_send(frame, 18);
    if (_wait_ack(RD03_ACK_AUTO_GEN, payload, 500) && 
            payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[AUTO] auto gen start OK\n");
    } else {
        log_print("[AUTO] auto gen start FAILED\n");
        rd03_param_cache.auto_gen_done = true;
        // 不管成败都要退 cfg
        rd03_clear_buf();
        rd03_send(RD03_EXIT_CFG, sizeof(RD03_EXIT_CFG));
        _wait_ack(RD03_ACK_EXIT_CFG, payload, 500);
        return;
    }

    // 3. 轮询进度 0x0A，最多等 30 秒
    log_print("[AUTO] step 3: polling progress...\n");
    unsigned long deadline = millis() + RD03_AUTO_GEN_MAX_DELAY;
    uint8_t prog_frame[12];
    rd03_build_gen_prog_frame(prog_frame);
    int last_progress = -1;
    while (millis() < deadline) {
        rd03_clear_buf();
        rd03_send(prog_frame, 12);
        if (_wait_ack(RD03_ACK_GEN_PROG, payload, 500) && payload.length() >= 4) {
            // payload[2] = 百分比小端低字节
            int progress = (uint8_t)payload[2];
            if (progress != last_progress) {
                log_print("[AUTO] progress: %d%%\n", progress);
                last_progress = progress;
            }
            if (progress >= 100) {
                log_print("[AUTO] progress: 100% DONE\n");
                break;
            }
        }
        delay(500);   // 每 500ms 查一次
    }
    if (millis() >= deadline && last_progress < 100) {
        log_print("[AUTO] polling TIMEOUT (%d s, not finished)\n", RD03_AUTO_GEN_MAX_DELAY / 1000);
    }
        
// 4. 查询自动门限干扰状态 0x14
    log_print("[AUTO] step 4: query interference\n");
    rd03_clear_buf();
    uint8_t interf_frame[12];
    rd03_build_gen_interf_frame(interf_frame);
    rd03_send(interf_frame, 12);
    if (_wait_ack(RD03_ACK_GEN_INTERF, payload, 500) && payload.length() >= 4) {
        uint16_t st = (uint8_t)payload[0] | ((uint8_t)payload[1] << 8);
        uint16_t gates = (uint8_t)payload[2] | ((uint8_t)payload[3] << 8);
        if (st == 0) {            
            log_print("[AUTO] interference: none\n");
        } else {
            // 把位图解码成具体门号，如 0x003C → "门2,3,4,5"
            int offset = snprintf(gates_log, sizeof(gates_log), "[AUTO] interference gates: ");
            int first = 1;
            for (int g = 0; g < RD03_GATE_COUNT; g++) {
                if (gates & (1 << g)) {
                    if (!first) offset += snprintf(gates_log + offset, sizeof(gates_log) - offset, ",");
                    offset += snprintf(gates_log + offset, sizeof(gates_log) - offset, "门%d", g);
                    first = 0;
                }
            }
            snprintf(gates_log + offset, sizeof(gates_log) - offset, " (0x%04X)\n", gates);
            log_print(gates_log);
        }
    } else {
        log_print("[AUTO] query interference FAILED\n");
    }
    // 4. exit cfg
    log_print("[AUTO] step 5: exit cfg\n");

    rd03_clear_buf();
    rd03_send(RD03_EXIT_CFG, sizeof(RD03_EXIT_CFG));
    if (_wait_ack(RD03_ACK_EXIT_CFG, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[AUTO] exit cfg OK\n");
    } else {
        log_print("[AUTO] exit cfg FAILED\n");
    }

    rd03_param_cache.auto_gen_done = true;
    log_print("[AUTO] ===== all done =====\n");
}


/* 写入参数业务流程 */
static void _rd03_do_write_params() {
    static uint8_t frame[18];   // 静态不占栈
    String payload;

    // 1. enter cfg
    log_print("[WRITE] step 1: enter cfg\n");
    rd03_clear_buf();
    rd03_send(RD03_ENTER_CFG, sizeof(RD03_ENTER_CFG));
    if (_wait_ack(RD03_ACK_ENTER_CFG, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[WRITE] enter cfg OK\n");
    }else{
        log_print("[WRITE] enter cfg FAILED, abort\n");
        rd03_param_cache.write_done = true;
        return;
    }

    // 2. 写 max_dist
    log_print("[WRITE] step 2: write max_dist=%d\n", rd03_param_cache.max_dist);
    rd03_clear_buf();
    rd03_build_write_param_frame(RD03_PARAM_MAX_DIST, rd03_param_cache.max_dist, frame);
    rd03_send(frame, 18);
    if (_wait_ack(RD03_ACK_WRITE_PARAM, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[WRITE] max_dist OK\n");
    } else {
        log_print("[WRITE] max_dist FAILED\n");
        rd03_param_cache.write_done = true;
        return;
    }

    // 3. 写 min_dist
    log_print("[WRITE] step 3: write min_dist=%d\n", rd03_param_cache.min_dist);
    rd03_clear_buf();
    rd03_build_write_param_frame(RD03_PARAM_MIN_DIST, rd03_param_cache.min_dist, frame);
    rd03_send(frame, 18);
    if (_wait_ack(RD03_ACK_WRITE_PARAM, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[WRITE] min_dist OK\n");
    } else {
        log_print("[WRITE] min_dist FAILED\n");
        rd03_param_cache.write_done = true;
        return;
    }

    // 4. 写 disappear
    log_print("[WRITE] step 4: write disappear=%d\n", rd03_param_cache.disappear);
    rd03_clear_buf();
    rd03_build_write_param_frame(RD03_PARAM_DISAPPEAR_DELAY, rd03_param_cache.disappear, frame);
    rd03_send(frame, 18);
    if (_wait_ack(RD03_ACK_WRITE_PARAM, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[WRITE] disappear OK\n");
    } else {
        log_print("[WRITE] disappear FAILED\n");
        rd03_param_cache.write_done = true;
        return;
    }

    // 5. exit cfg
    log_print("[WRITE] step 5: exit cfg\n");
    rd03_clear_buf();
    rd03_send(RD03_EXIT_CFG, sizeof(RD03_EXIT_CFG));
    if (_wait_ack(RD03_ACK_EXIT_CFG, payload, 500)
        && payload.length() >= 2 && (uint8_t)payload[0] == 0 && (uint8_t)payload[1] == 0) {
        log_print("[WRITE] exit cfg OK\n");
    } else {
        log_print("[WRITE] exit cfg FAILED\n");
        rd03_param_cache.write_done = true;
        return;
    }

    rd03_param_cache.write_done = true;
    log_print("[WRITE] ===== all done =====\n");
}

void rd03_auto_gen_start() {
    rd03_param_cache.auto_gen_done = false;
    rd03_param_cache.auto_gen_start = true;
}

void rd03_write_param_start() {
    rd03_param_cache.write_start = true;
    rd03_param_cache.write_done = false;
}

void rd03_param_start() {
    memset(&rd03_param_cache, 0, sizeof(rd03_param_cache));
    rd03_param_cache.param_reading_index = 0;   // 标记"开始读"
    rd03_param_cache.param_ready = false;
}

void rd03_loop() {
    bool first = true;
    while (RD03.available()) {
        char c = RD03.read();
        rx_buf += c;
        // if (first) { log_print("[RX] "); first = false; }
        // log_print("%02X ", (unsigned char)c);
        if (rx_buf.length() > RX_BUF_MAX) {
            rx_buf = rx_buf.substring(rx_buf.length() - RX_BUF_MAX);
        }
    }
    // if (!first) {
    //     log_print("\n");
    // }
}

/* FreeRTOS 相关 */
// Serial Task：持续消费 UART，独立于 Web handler 跑在 CPU1
void rd03_serial_task(void *arg)
 {
    while (true) {
        rd03_loop();
        // 检测是否需要开始读参数
        if (rd03_param_cache.param_reading_index == 0 && !rd03_param_cache.param_ready) {
            _rd03_do_read_params();
        }
        if (rd03_param_cache.auto_gen_start == true) {
            rd03_param_cache.auto_gen_start = false;
            _rd03_do_auto_gen();
        }
        if (rd03_param_cache.write_start == true)
        {
            rd03_param_cache.write_start = false;
            _rd03_do_write_params();
        }        
        vTaskDelay(pdMS_TO_TICKS(2));   // 空转约 2ms 让出 CPU
    }
}


void rd03_setup() {
    RD03.begin(RD03_BAUD_RATE, SERIAL_8N1, RD03_RX_PIN, RD03_TX_PIN);
    xTaskCreatePinnedToCore(rd03_serial_task, "rd03_serial", 4096, nullptr, 2, nullptr, 1);
    log_print("[RTOS] rd03_serial_task started on CPU1\n");
}


