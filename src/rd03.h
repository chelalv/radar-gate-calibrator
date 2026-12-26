#ifndef RD03_CONFIG_H
#define RD03_CONFIG_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/* ========== 1. 引脚 & 波特率 ========== */
#define RD03_TX_PIN      6 
#define RD03_RX_PIN      5  
#define RD03_BAUD_RATE    115200

/* ========== 2. 缓冲区大小 ========== */
#define RX_BUF_MAX        128
#define RD03_GATE_COUNT   16

/* ========== 3. 帧结构常量（帧头 / 帧尾 / 长度） ========== */
static const uint8_t RD03_HEADER[4]   = {0xFD, 0xFC, 0xFB, 0xFA};
static const uint8_t RD03_TAIL[4]     = {0x04, 0x03, 0x02, 0x01};
static const uint8_t RD03_CMD_LEN_2[] = {0x02, 0x00};
static const uint8_t RD03_CMD_LEN_4[] = {0x04, 0x00};

/* ========== 4. 请求命令字 ========== */
static const uint8_t RD03_CMD_ENTER_CFG[]  = {0xFF, 0x00};
static const uint8_t RD03_CMD_EXIT_CFG[]   = {0xFE, 0x00};
static const uint8_t RD03_CMD_READ_VERSION[] = {0x00, 0x00};
static const uint8_t RD03_CMD_READ_PARAM[] = {0x08, 0x00};
static const uint8_t RD03_CMD_AUTO_GEN[]   = {0x09, 0x00};
static const uint8_t RD03_CMD_GEN_PROG[]  = {0x0A, 0x00};
static const uint8_t RD03_CMD_GEN_INTERF[]  = {0x14, 0x00};
static const uint8_t RD03_CMD_WRITE_PARAM[] = {0x07, 0x00};

/* ========== 5. 响应命令字（请求字 + 0x01） ========== */
static const uint8_t RD03_ACK_ENTER_CFG[]   = {0xFF, 0x01};
static const uint8_t RD03_ACK_EXIT_CFG[]    = {0xFE, 0x01};
static const uint8_t RD03_ACK_READ_VERSION[] = {0x00, 0x01};
static const uint8_t RD03_ACK_READ_PARAM[]  = {0x08, 0x01};
static const uint8_t RD03_ACK_AUTO_GEN[]    = {0x09, 0x01};
static const uint8_t RD03_ACK_GEN_PROG[]    = {0x0A, 0x01};
static const uint8_t RD03_ACK_GEN_INTERF[]  = {0x14, 0x01};
static const uint8_t RD03_ACK_WRITE_PARAM[] = {0x07, 0x01};

/* ========== 6. 参数 ID（表 7） ========== */
#define RD03_PARAM_MIN_DIST        0x0000
#define RD03_PARAM_MAX_DIST        0x0001
#define RD03_PARAM_DISAPPEAR_DELAY 0x0004
#define RD03_PARAM_POWER_ALARM     0x0005
#define RD03_PARAM_TRIGGER_BASE    0x0010
#define RD03_PARAM_HOLD_BASE       0x0020
#define RD03_PARAM_MICRO_BASE      0x0030
/* ========== 7. 自动门限生成系数（10倍放大） ========== */
// 系数值 = 实际系数 × 10，例如想让触发系数 = 2，则写 20 (0x0014)
// 范围：0x000A(1.0) ~ 0x00C8(20.0)
#define RD03_AUTO_GEN_TRIGGER_COEF   20   // 触发门系数 2.0
#define RD03_AUTO_GEN_HOLD_COEF      20   // 保持门系数 2.0
#define RD03_AUTO_GEN_MICRO_COEF     20   // 微动门系数 2.0
#define RD03_AUTO_GEN_MAX_DELAY      60000*3 // 最大等待时间 3min

/* ========== 7. 预构造的固定帧 ========== */
const uint8_t RD03_ENTER_CFG_VALUE[2] = {0x01, 0x00};

const uint8_t RD03_ENTER_CFG[14] = {
    RD03_HEADER[0], RD03_HEADER[1], RD03_HEADER[2], RD03_HEADER[3],
    RD03_CMD_LEN_4[0], RD03_CMD_LEN_4[1],
    RD03_CMD_ENTER_CFG[0], RD03_CMD_ENTER_CFG[1],
    RD03_ENTER_CFG_VALUE[0], RD03_ENTER_CFG_VALUE[1],
    RD03_TAIL[0], RD03_TAIL[1], RD03_TAIL[2], RD03_TAIL[3]
};

const uint8_t RD03_EXIT_CFG[12] = {
    RD03_HEADER[0], RD03_HEADER[1], RD03_HEADER[2], RD03_HEADER[3],
    RD03_CMD_LEN_2[0], RD03_CMD_LEN_2[1],
    RD03_CMD_EXIT_CFG[0], RD03_CMD_EXIT_CFG[1],
    RD03_TAIL[0], RD03_TAIL[1], RD03_TAIL[2], RD03_TAIL[3]
};

const uint8_t RD03_READ_VERSION[12] = {
    RD03_HEADER[0], RD03_HEADER[1], RD03_HEADER[2], RD03_HEADER[3],
    RD03_CMD_LEN_2[0], RD03_CMD_LEN_2[1],
    RD03_CMD_READ_VERSION[0], RD03_CMD_READ_VERSION[1],
    RD03_TAIL[0], RD03_TAIL[1], RD03_TAIL[2], RD03_TAIL[3]
};

/* ========== 8. 数据结构 & 全局变量（extern） ========== */
// 参数缓存（Serial Task 写，Web handler 只读）
struct rd03_param_cache_t {
    bool     param_ready;          // true = 全部读完
    int      param_reading_index;  // 0=未开始, 1~7=正在读, 8=完成
    bool     enter_ok;
    bool     exit_ok;
    char     version[64];
    bool     auto_gen_start;
    bool     auto_gen_done;
    bool     write_start;             // true = 开始写入
    bool     write_done;            // true = 写入完成
    uint32_t max_dist;
    uint32_t min_dist;
    uint32_t disappear;
    float    trigger[RD03_GATE_COUNT];
    float    hold[RD03_GATE_COUNT];
    float    micro[RD03_GATE_COUNT];
};

extern rd03_param_cache_t rd03_param_cache;

/* ========== 9. 函数声明 ========== */
void rd03_send(const uint8_t *frame, size_t len);
String rd03_get_data();
// 让 Serial Task 开始读取参数（立即返回，后台跑）
void rd03_param_start();
void rd03_auto_gen_start();
void rd03_write_param_start();
void rd03_setup();

#endif