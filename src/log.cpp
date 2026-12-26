

#include "log.h"

HardwareSerial LOG(0);
static char buf[256];
static String debug_log_buf = "";

void web_read_log(String &out) {
    out = debug_log_buf;
    debug_log_buf = "";
}


void append_debug_log(const String &msg) {
    debug_log_buf += msg;
    if (debug_log_buf.length() > DEBUG_LOG_MAX) {
        debug_log_buf = debug_log_buf.substring(debug_log_buf.length() - DEBUG_LOG_MAX);
    }
}

void log_print(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    
    LOG.print(buf);
    append_debug_log(String(buf));
}
void log_setup() {
    LOG.begin(LOG_BAUD_RATE, SERIAL_8N1, LOG_RX_PIN, LOG_TX_PIN);
}
