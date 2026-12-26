
#include "log.h"
#include "html.h"
#include "web.h"
#include "rd03.h"

// ---- HTTP Handler ----
void handle_root() 
{
    // ========== 打印来访客户端 IP + 手机型号 ==========
    IPAddress ip = server.client().remoteIP();
    String ua = server.hasHeader("User-Agent") ? server.header("User-Agent") : "(none)";
    log_print("[HTTP] GET / from %s  UA: %s\n", ip.toString().c_str(), ua.c_str());
    
    String html = String(R"PAGE(<!DOCTYPE html>
<html>
<head>
    <meta charset='utf-8'>
    <title>RD03 控制台</title>
    <style>
        body {
            font-family: monospace;
            background: #1e1e1e;
            color: #ddd;
            padding: 12px;
            margin: 0;
        }
        h3 {
            color: #4ec9b0;
            margin: 0 0 12px 0;
        }
        .card {
            background: #2a2a2a;
            border-radius: 8px;
            padding: 16px;
            margin-bottom: 16px;
            border: 1px solid #3a3a3a;
        }
        .row {
            display: flex;
            align-items: center;
            gap: 8px;
            margin-bottom: 10px;
            flex-wrap: wrap;
        }
        .row .field {
            display: flex;
            align-items: center;
            gap: 4px;
        }
        .row label {
            font-size: 14px;
        }
        .row input[type=number] {
            width: 75px;
            padding: 6px;
            background: #1e1e1e;
            border: 1px solid #555;
            border-radius: 4px;
            color: #ddd;
            font-family: monospace;
            font-size: 14px;
        }
        .grid {
            display: grid;
            grid-template-columns: repeat(8, auto);
            gap: 4px;
            margin-bottom: 8px;
            justify-content: start;  /* ✅整体左对齐，不再拉伸铺满整行 */
        }
        .grid input {
            width: 65px;
            box-sizing: border-box;
            padding: 6px 2px;
            background: #1e1e1e;
            border: 1px solid #555;
            border-radius: 4px;
            color: #ddd;
            font-family: monospace;
            font-size: 13px;
            text-align: center;
        }
        #toggleBtn {
            font-size: 28px;
            padding: 24px 48px;
            cursor: pointer;
            border: none;
            border-radius: 10px;
            color: #fff;
            background: #4caf50;
            min-width: 280px;
        }
        #toggleBtn.off { background: #4caf50; }
        #toggleBtn.on  { background: #f44336; }
        .smallBtn {
            padding: 8px 16px;
            font-size: 14px;
            cursor: pointer;
            border: none;
            border-radius: 6px;
            color: #fff;
            background: #2196f3;
        }
        .smallBtn.gray { background: #666; }
        #log {
            background: #1e1e1e;
            padding: 10px;
            border-radius: 6px;
            word-break: break-all;
            white-space: pre-wrap;
            min-height: 80px;
            max-height: 40vh;
            overflow-y: auto;
            overflow-anchor: none;
            font-size: 13px;
        }
        .log-line {
            display: flex;
            gap: 10px;
            padding: 2px 0;
            border-bottom: 1px solid #333;
        }
        .log-hex {
            color: #ce9178;
            flex: 1;
        }
        .log-str {
            color: #9cdcfe;
            flex: 1;
        }
    </style>
</head>
<body>

    <!-- ========== 区块1：参数配置 ========== -->
    <div class="card">
        <h3>参数配置 <span id="ver" style="font-size:13px;color:#888;font-weight:normal;margin-left:8px;"></span></h3>

        <div class="row">
            <div class="field"><label>最小距离(厘米)</label><input type="number" id="minDist" value="0" min="10" max="50"></div>
            <div class="field"><label>最大距离(厘米)</label><input type="number" id="maxDist" value="50" min="10" max="100"></div>
            <div class="field"><label>目标消失延迟(秒)</label><input type="number" id="disappearDelay" value="5" min="0" max="10"></div>
        </div>

        <h3 style="font-size:14px;margin-top:16px;">触发门限 (0°~96.32dB)</h3>
        <div class="grid" id="triggerGrid"></div>

        <h3 style="font-size:14px;margin-top:16px;">保持门限 (0°~96.32dB)</h3>
        <div class="grid" id="holdGrid"></div>

        <h3 style="font-size:14px;margin-top:16px;">微动门限 (0°~96.32dB)</h3>
        <div class="grid" id="microGrid"></div>

        <div class="row" style="margin-top:16px;">
            <button class="smallBtn" id="btnRead" onclick="readParam()">读取参数</button>
            <button class="smallBtn" onclick="autoGenerate()">生成自动门限</button>
            <button class="smallBtn" onclick="writeParam()">写入参数</button>
            <button class="smallBtn gray" onclick="loadConfig()">载入配置文件</button>
            <button class="smallBtn gray" onclick="saveConfig()">保存配置文件</button>
        </div>
    </div>

    <!-- ========== 区块2：串口日志（HEX+STR合并）========== -->
    <div class="card">
        <h3>串口数据（每 500ms 刷新）</h3>
        <div id='log'></div>
    </div>

    <script>
        // ========== 生成门限输入格 ==========
        const TRIGGER_DEFAULTS = [
            57.72, 58.8, 51.59, 43.54, 43.98, 42.1, 40.54, 38.35,
            37.02, 37.91, 38.35, 12, 38.53, 36.58, 35.29, 35
        ];
        const HOLD_DEFAULTS = [
            57.88, 58.67, 51.49, 45.43, 43.12, 42.28, 37.14, 38.15,
            39.64, 38.79, 36.45, 36.14, 35.88, 0, 0, 0
        ];
        const MICRO_DEFAULTS = [
            57.72, 58.8, 51.59, 43.54, 43.98, 42.1, 40.54, 38.35,
            37.02, 37.91, 38.35, 12, 38.53, 36.58, 35.29, 35
        ];

        function buildGrid(id, defaults) {
            const el = document.getElementById(id);
            defaults.forEach((v, i) => {
                const inp = document.createElement('input');
                inp.type = 'number';
                inp.step = '0.01';
                inp.value = v;
                el.appendChild(inp);
            });
        }
        buildGrid('triggerGrid', TRIGGER_DEFAULTS);
        buildGrid('holdGrid', HOLD_DEFAULTS);
        buildGrid('microGrid', MICRO_DEFAULTS);

        // ========== 读取传感器设置（自动进出命令模式）==========
        async function readParam() {
            const btn = document.getElementById('btnRead');
            btn.disabled = true;
            btn.style.opacity = '0.5';
            btn.style.cursor = 'not-allowed';
            const verEl = document.getElementById('ver');
            verEl.textContent = '已启动，等待中...';
            verEl.style.color = '#888';
            try {
                await fetch('/param_start');
            } catch (e) {
                verEl.textContent = '启动失败';
                verEl.style.color = '#f44336';
                console.error('param_start error', e);
            }
        }
        async function autoGenerate() {
            const btn = event.target;
            btn.disabled = true;
            btn.style.opacity = '0.5';
            btn.style.cursor = 'not-allowed';
            try {
                await fetch('/auto_gen_start');
            } catch (e) {
                btn.disabled = false;
                btn.style.opacity = '';
                btn.style.cursor = '';
                console.error('auto_gen_start error', e);
            }
        }
        async function writeParam() {
            const btn = event.target;
            btn.disabled = true;
            btn.style.opacity = '0.5';
            btn.style.cursor = 'not-allowed';
            try {
                await fetch('/write_param_start');
            } catch (e) {
                btn.disabled = false;
                btn.style.opacity = '';
                btn.style.cursor = '';
                console.error('write_param_start error', e);
            }
        }
        async function writeParam() {
            const btn = event.target;
            btn.disabled = true;
            btn.style.opacity = '0.5';
            btn.style.cursor = 'not-allowed';
            // 从输入框读值
            const body = JSON.stringify({
                minDist:      parseInt(document.getElementById('minDist').value),
                maxDist:      parseInt(document.getElementById('maxDist').value),
                disappearDelay: parseInt(document.getElementById('disappearDelay').value)
            });
            try {
                await fetch('/write_param_start', {
                    method: 'POST',
                    headers: {'Content-Type': 'application/json'},
                    body: body
                });
            } catch (e) {
                btn.disabled = false;
                btn.style.opacity = '';
                btn.style.cursor = '';
                console.error('write_param_start error', e);
            }
        }
        function loadConfig() {
            alert('载入配置文件 - 功能开发中');
        }
        function saveConfig() {
            alert('保存配置文件 - 功能开发中');
        }

        // ========== 串口日志（HEX+STR合并显示）==========
        const MAX_LINES = __MAX_LOG_LINES__;
        const logEl = document.getElementById('log');

        function appendLog(hex, str) {
            if (!hex && !str) return;
            const now = new Date();
            const timestamp = now.toLocaleTimeString('zh-CN', { hour12: false }) +
            ':' + String(now.getMilliseconds()).padStart(3, '0');
            const line = document.createElement('div');
            line.className = 'log-line';
            line.innerHTML = '<span class="log-hex"></span><span class="log-str"></span>';
            line.querySelector('.log-hex').textContent = hex || '';
            line.querySelector('.log-str').textContent = `[${timestamp}]` + (str || '');

            // 走到这里：保证用户在底部，直接追加+裁剪+滚到底
            while (logEl.children.length >= MAX_LINES) {
                logEl.removeChild(logEl.firstChild);
            }
            logEl.appendChild(line);
            logEl.scrollTop = logEl.scrollHeight;
        }


        async function refresh() {
            try {
                const r = await fetch('/refresh');
                const d = await r.json();

                const distToBottom = logEl.scrollHeight - logEl.scrollTop - logEl.clientHeight;
                const wasAtBottom = distToBottom < 20;
                if(wasAtBottom){
                    appendLog(d.hex, d.str);
                }
                // 自动门限完成 → 恢复按钮 + 弹提示
                if (d.auto_gen_done) {
                    const buttons = document.querySelectorAll('button[onclick="autoGenerate()"]');
                    buttons.forEach(btn => {
                        if (btn.disabled) {
                            btn.disabled = false;
                            btn.style.opacity = '';
                            btn.style.cursor = '';
                            alert('自动门限生成完成！');
                        }
                    });
                    // 重置标志，避免每次 refresh 都弹
                    d.auto_gen_done = false;
                }
                if (d.write_done) {
                    const buttons = document.querySelectorAll('button[onclick="writeParam()"]');
                    buttons.forEach(btn => {
                        if (btn.disabled) {
                            btn.disabled = false;
                            btn.style.opacity = '';
                            btn.style.cursor = '';
                            alert('参数写入完成！');
                        }
                    });
                    // 重置标志，避免每次 refresh 都弹
                    d.write_done = false;
                }
                // 参数读取完成 → 填充 UI
                if (d.ready) {
                    // 恢复「读取」按钮
                    const btn = document.getElementById('btnRead');
                    btn.disabled = false;
                    btn.style.opacity = '';
                    btn.style.cursor = '';
                    const verEl = document.getElementById('ver');
                    if (d.version) {
                        verEl.textContent = '固件版本: ' + d.version;
                        verEl.style.color = '#4ec9b0';
                    } else {
                        verEl.textContent = '固件版本: 读取失败';
                        verEl.style.color = '#f44336';
                    }
                    if (d.enter_ok && d.exit_ok) {
                        document.getElementById('minDist').value = d.min_dist;
                        document.getElementById('maxDist').value = d.max_dist;
                        document.getElementById('disappearDelay').value = d.disappear;
                        const fillGrid = (gridId, arr) => {
                            if (!arr) return;
                            const inputs = document.getElementById(gridId).querySelectorAll('input');
                            for (let i = 0; i < inputs.length && i < arr.length; i++) {
                                inputs[i].value = arr[i];
                            }
                        };
                        fillGrid('triggerGrid', d.trigger);
                        fillGrid('holdGrid', d.hold);
                        fillGrid('microGrid', d.micro);
                    }
                }
            } catch (e) {}
        }

        refresh();
        setInterval(refresh, 1000);
    </script>
</body>
</html>)PAGE");
    html.replace("__MAX_LOG_LINES__", String(MAX_LOG_LINES));
    server.send(200, "text/html", html);
}