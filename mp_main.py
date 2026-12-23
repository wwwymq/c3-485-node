# ESP32-C3 SuperMini + MAX485: Modbus RTU node (asyncio version)
# - WebUI  :80  status / live poll values / poll config manager / online file upload
# - MQTT   :   poll results -> broker (one topic per task)
# - TCP 502:   passthrough <-> 485 (pauses polling while client connected)
# Wiring (verified): DI->GPIO5, RO->GPIO6, DE->GPIO4, RE->GND, VCC->3V3
import asyncio, time, socket, struct, network, json, os, gc
import machine
from machine import UART, Pin

# ---- config ----
SSID, PWD = "EMTEK", "emtek300938"
STATIC_IP = ("172.16.9.160", "255.255.252.0", "172.16.8.103", "172.16.8.103")
BROKER = ("172.16.8.103", 1883)
MQ_USER, MQ_PASS = "modbus", "Mb485Node2026"
MQ_PREFIX = "modbus/node"
WEB_PORT = 80
TCP_PORT = 502
CFG_FILE = "config.json"

DEFAULT_CFG = {
    "uart": {"baud": 9600, "bits": 8, "parity": "N", "stop": 1},
    "tasks": [
        {"name": "meter1", "slave": 1, "func": 3, "start": 0, "qty": 8, "interval_ms": 1000}
    ]
}

BOOT = time.ticks_ms()

# ---- RS485 (UART1, manual DE/RE module, RE tied to GND) ----
u = UART(1, baudrate=9600, tx=5, rx=6, timeout=10, rxbuf=1024)
de = Pin(4, Pin.OUT)
de.value(0)
mb_lock = asyncio.Lock()


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


# ---- config persistence ----
def load_cfg():
    try:
        with open(CFG_FILE) as f:
            return json.load(f)
    except Exception:
        return json.loads(json.dumps(DEFAULT_CFG))


def save_cfg(cfg):
    with open(CFG_FILE, "w") as f:
        json.dump(cfg, f)


CONFIG = load_cfg()


# ---- UART (re)configuration from cfg (baud/parity/stop, hot-applyable) ----
UART_RELOAD = False


def apply_uart():
    global UART_RELOAD
    uc = CONFIG.get("uart") or {}
    par = str(uc.get("parity", "N")).upper()
    u.init(baudrate=int(uc.get("baud", 9600)), bits=int(uc.get("bits", 8)),
           parity=None if par == "N" else (0 if par == "E" else 1),
           stop=int(uc.get("stop", 1)), tx=5, rx=6, timeout=10, rxbuf=1024)
    UART_RELOAD = False


apply_uart()


# ---- Modbus RTU ----
def build_req(t):
    """read: 1/2/3/4 (qty limited); write: 5/6 use values[0], 15/16 use values list"""
    slave, f = int(t["slave"]), int(t["func"])
    start, qty = int(t["start"]), int(t.get("qty", 1))
    if f in (1, 2, 3, 4):
        if f in (3, 4) and not (1 <= qty <= 125):
            return None
        if f in (1, 2) and not (1 <= qty <= 2000):
            return None
        body = bytes([slave, f]) + struct.pack(">HH", start, qty)
    elif f == 5:                      # write single coil
        vals = t.get("values") or []
        body = bytes([slave, f]) + struct.pack(">HH", start, 0xFF00 if (vals and vals[0]) else 0)
    elif f == 6:                      # write single register
        vals = t.get("values") or []
        body = bytes([slave, f]) + struct.pack(">HH", start, int(vals[0] if vals else 0) & 0xFFFF)
    elif f == 15:                     # write multiple coils
        vals = [int(v) for v in (t.get("values") or [])]
        qty = len(vals)
        if not (1 <= qty <= 1968):
            return None
        nb = (qty + 7) // 8
        bits = bytearray(nb)
        for i, v in enumerate(vals):
            if v:
                bits[i // 8] |= 1 << (i % 8)
        body = bytes([slave, f]) + struct.pack(">HHB", start, qty, nb) + bytes(bits)
    elif f == 16:                     # write multiple registers
        vals = [int(v) & 0xFFFF for v in (t.get("values") or [])]
        qty = len(vals)
        if not (1 <= qty <= 123):
            return None
        body = bytes([slave, f]) + struct.pack(">HHB", start, qty, 2 * qty)
        for v in vals:
            body += struct.pack(">H", v)
    else:
        return None
    c = crc16(body)
    return body + bytes([c & 0xFF, c >> 8])


def resp_len_for(req):
    f = req[1]
    if f in (3, 4):
        return 5 + 2 * ((req[4] << 8) | req[5])
    if f in (1, 2):
        return 5 + (((req[4] << 8) | req[5]) + 7) // 8
    if f in (5, 6, 15, 16):
        return 8
    return 21


def mb_exchange(frame):
    """send frame on 485, collect reply; returns cleaned frame or raw bytes"""
    u.read(300)                       # flush anything pending
    de.value(1)
    u.write(frame)
    while not u.txdone():
        pass
    de.value(0)
    # flush self-echo until 2ms of silence
    last = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), last) < 2:
        if u.read(64):
            last = time.ticks_ms()
    time.sleep_ms(30)                 # let the reply start before reading
    want = resp_len_for(frame)
    # window scales with frame size: ~1.1ms/byte at 9600 + margin
    window = max(60, want * 2 + 80)
    d = b""
    t_last = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t_last) < window:
        c = u.read(256)
        if c:
            d += c
            t_last = time.ticks_ms()
        if len(d) >= want:
            break
    # strip leading bus-glitch bytes: return first CRC-valid RTU frame
    f = frame[1]
    for i in range(len(d) - 3):
        if d[i + 1] == f or d[i + 1] == (f | 0x80):
            seg = d[i:]
            for L in range(4, len(seg) + 1):
                fr = seg[:L]
                c2 = fr[-2] | (fr[-1] << 8)
                if c2 == crc16(fr[:-2]):
                    return fr
    return d


def parse_resp(req, d):
    """returns register list / coil bit list or None"""
    if len(d) < 5 or d[0] != req[0]:
        return None
    f = d[1]
    if f & 0x80:
        return None                   # modbus exception
    if f in (3, 4) and d[2] == 2 * ((req[4] << 8) | req[5]):
        return [(d[3 + i * 2] << 8) | d[4 + i * 2] for i in range(d[2] // 2)]
    if f in (1, 2):
        qty = (req[4] << 8) | req[5]
        if d[2] == (qty + 7) // 8:
            out = []
            for i in range(qty):
                out.append((d[3 + i // 8] >> (i % 8)) & 1)
            return out
    if f in (5, 6, 15, 16):
        # write echo: first 6 bytes (addr, func, start, data) mirror the request
        if len(d) == 8 and d[:6] == req[:6]:
            return ["ok"]
        return None
    return None


def conv_regs(t, regs):
    """per-task data conversion: signed always applies; scale/offset gated by conv.enable"""
    cv = t.get("conv") or {}
    signed = cv.get("signed", False)
    do_cv = bool(cv) and cv.get("enable", True)   # legacy conv without enable -> on
    scale = cv.get("scale", 1)
    off = cv.get("offset", 0)
    out = []
    for v in regs:
        if signed:
            v = v - 65536 if v >= 32768 else v
        if do_cv:
            x = v * scale + off
            if isinstance(x, float):
                x = round(x, 3)
                if x == int(x):
                    x = int(x)
            out.append(x)
        else:
            out.append(v)
    return out


# ---- shared state ----
state = {"polls": {}}
mq_state = "init"
sock = None
pt_client = None


# ---- coroutine registry: dynamic spawn/kill lifecycle ----
TASKS = {}


def spawn(name, coro):
    if name in TASKS:
        return False, "already running"
    TASKS[name] = asyncio.create_task(coro)
    return True, "started"


def kill(name):
    t = TASKS.pop(name, None)
    if t is None:
        return False, "not running"
    t.cancel()                        # CancelledError delivered at next await
    return True, "stop requested"


def spawn_extra(mod):
    """import uploaded module, inject shared helpers, run its async run()"""
    m = __import__(mod)
    shared = {"mb_lock": mb_lock, "build_req": build_req, "parse_resp": parse_resp,
              "mb_exchange": mb_exchange, "mq_pub": mq_pub, "state": state,
              "BOOT": BOOT, "topic": topic.rsplit("/", 1)[0], "stopic": stopic,
              "conv_regs": conv_regs, "crc16": crc16}
    for k, v in shared.items():
        setattr(m, k, v)
    if not hasattr(m, "run"):
        raise AttributeError("module needs async def run()")
    return spawn("extra/" + mod, m.run())


def restart_extra(mod):
    """reload module code: stop task, drop import cache, spawn again"""
    import sys
    if "extra/" + mod in TASKS:
        kill("extra/" + mod)
        sys.modules.pop(mod, None)
    ok, msg = spawn_extra(mod)
    if not ok:
        raise OSError(msg)


def apply_services():
    """sync running coroutines with config: services + extras lists"""
    svc = CONFIG.get("services") or {}
    for name in ("mqtt", "passthrough"):
        want = svc.get(name, True)
        if want and name not in TASKS:
            spawn(name, mqtt_task() if name == "mqtt" else passthrough_task())
        elif not want and name in TASKS:
            kill(name)
    want_ex = set(str(x) for x in (CONFIG.get("extras") or []))
    for h in [n for n in TASKS if n.startswith("extra/")]:
        if h.split("/", 1)[1] not in want_ex:
            kill(h)
    for mod in sorted(want_ex):
        if "extra/" + mod not in TASKS:
            try:
                spawn_extra(mod)
            except Exception as e:
                print("extra:", mod, "load fail:", e)


def mq_pub(topic, payload):
    global sock
    if sock is None:
        return False
    try:
        p = struct.pack(">H", len(topic)) + topic.encode() + payload.encode()
        sock.send(b"\x30" + enc_len(len(p)) + p)
        return True
    except OSError:
        try:
            sock.close()
        except OSError:
            pass
        sock = None
        return False


def enc_len(n):
    out = b""
    while True:
        b = n % 128
        n //= 128
        if n:
            b |= 0x80
        out += bytes([b])
        if not n:
            return out


# ---- WiFi ----
w = network.WLAN(network.STA_IF)
w.active(True)
w.ifconfig(STATIC_IP)
w.connect(SSID, PWD)
t0 = time.ticks_ms()
while not w.isconnected() and time.ticks_diff(time.ticks_ms(), t0) < 30000:
    time.sleep_ms(300)
print("wifi:", w.isconnected(), w.ifconfig()[0])
mac = "".join("%02x" % b for b in w.config("mac"))
topic = "%s/%s/data" % (MQ_PREFIX, mac)
stopic = "%s/%s/status" % (MQ_PREFIX, mac)


# ---- tasks ----
async def mqtt_task():
    global sock, mq_state
    try:
        await _mqtt_loop()
    except asyncio.CancelledError:
        mq_state = "stopped"
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass
            sock = None
        print("mqtt: stopped")


async def _mqtt_loop():
    global sock, mq_state
    last_ping = 0
    while True:
        if sock is None:
            mq_state = "reconnecting" if w.isconnected() else "no-wifi"
            if not w.isconnected():
                await asyncio.sleep(2)
                continue
            try:
                s = socket.socket()
                s.settimeout(2)
                s.connect(BROKER)
                vh = b"\x00\x04MQTT\x04\xC2" + struct.pack(">H", 60)
                pl = struct.pack(">H", len(mac)) + mac.encode()
                pl += struct.pack(">H", len(MQ_USER)) + MQ_USER.encode()
                pl += struct.pack(">H", len(MQ_PASS)) + MQ_PASS.encode()
                s.send(b"\x10" + enc_len(len(vh) + len(pl)) + vh + pl)
                ack = s.recv(4)
                if ack[:2] != b"\x20\x02":
                    raise OSError("connack " + ack.hex())
                s.settimeout(0.05)
                sock = s
                mq_state = "connected"
                mq_pub(stopic, '{"online":true}')
                last_ping = time.ticks_ms()
                print("mqtt: connected")
            except OSError as e:
                print("mqtt: connect fail", e)
                try:
                    s.close()
                except OSError:
                    pass
                await asyncio.sleep(3)
                continue
        now = time.ticks_ms()
        if time.ticks_diff(now, last_ping) >= 30000:
            try:
                sock.send(b"\xc0\x00")
                last_ping = now
            except OSError:
                print("mqtt: ping fail")
                try:
                    sock.close()
                except OSError:
                    pass
                sock = None
                mq_state = "reconnecting"
                continue
        try:                              # drain PINGRESP etc.
            while sock.recv(64):
                pass
        except OSError:
            pass
        await asyncio.sleep(1)


async def poll_task():
    global pt_client
    last_run = {}
    while True:
        if UART_RELOAD:
            async with mb_lock:
                apply_uart()
            print("uart: re-applied", CONFIG.get("uart"))
        now = time.ticks_ms()
        pt_active = pt_client is not None
        for t in CONFIG.get("tasks", []):
            name = str(t.get("name", "task"))
            if not t.get("enable", True):
                state["polls"][name] = {"regs": None, "ok": False, "ts": -1, "stopped": True}
                continue
            if pt_active:
                state["polls"][name] = {"regs": None, "ok": False, "ts": -1, "paused": True}
                continue
            iv = int(t.get("interval_ms", 1000))
            if time.ticks_diff(now, last_run.get(name, 0)) < iv:
                continue
            last_run[name] = now
            req = build_req(t)
            if req is None:
                state["polls"][name] = {"regs": None, "ok": False, "ts": -1, "err": "bad func"}
                continue
            async with mb_lock:
                d = mb_exchange(req)
            regs = parse_resp(req, d)
            if regs is not None and req[1] <= 4:   # conv only for read funcs
                regs = conv_regs(t, regs)
            up_s = time.ticks_diff(time.ticks_ms(), BOOT) // 1000
            state["polls"][name] = {"regs": regs, "ok": regs is not None, "ts": up_s}
            if regs is not None:
                mq_pub("%s/%s" % (topic, name),
                       '{"regs":[' + ",".join(str(v) for v in regs) + "]}")
        await asyncio.sleep_ms(100)


async def passthrough_task():
    global pt_client, pt_srv
    try:
        await _pt_loop()
    except asyncio.CancelledError:
        print("tcp502: stopped")
        if pt_client is not None:
            try:
                pt_client.close()
            except OSError:
                pass
            pt_client = None
        try:
            pt_srv.close()
        except OSError:
            pass


async def _pt_loop():
    global pt_client, pt_srv
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("", TCP_PORT))
    srv.listen(1)
    srv.setblocking(False)
    pt_srv = srv
    print("tcp502: listening")
    while True:
        if pt_client is None:
            try:
                c, a = srv.accept()
                c.setblocking(False)
                pt_client = c
                print("tcp502: client", a)
            except OSError:
                pass
        else:
            data = None
            try:
                data = pt_client.recv(256)
                if not data:
                    raise OSError(0)      # peer closed
            except OSError as e:
                code = e.args[0] if e.args else 0
                if code != 11:            # EAGAIN = idle
                    print("tcp502: closed", code)
                    try:
                        pt_client.close()
                    except OSError:
                        pass
                    pt_client = None
            if data:
                async with mb_lock:
                    reply = mb_exchange(data)
                if reply:
                    pt_client.setblocking(True)
                    try:
                        pt_client.send(reply)
                    except OSError as e:
                        print("tcp502: send fail", e)
                        try:
                            pt_client.close()
                        except OSError:
                            pass
                        pt_client = None
                    if pt_client is not None:
                        pt_client.setblocking(False)
        await asyncio.sleep_ms(10)


# ---- WebUI ----
HTML = """<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>485 Node</title><style>
body{font-family:system-ui,sans-serif;margin:0;background:#f4f5f7;color:#222}
.card{background:#fff;border-radius:10px;margin:14px;padding:14px;box-shadow:0 1px 4px rgba(0,0,0,.08)}
h2{margin:4px 0 10px;font-size:17px}
table{border-collapse:collapse;width:100%;font-size:13px}
th,td{border:1px solid #ddd;padding:5px 7px;text-align:left}
th{background:#f0f2f5}
.badge{padding:2px 8px;border-radius:10px;font-size:12px;color:#fff}
.on{background:#2e9e5b}.off{background:#c0392b}
button,input,textarea,select{font-size:13px;padding:5px 8px;margin:2px;border:1px solid #ccc;border-radius:6px}
button{background:#3478f6;color:#fff;border:none;cursor:pointer}
button.red{background:#c0392b}
textarea{width:100%;height:150px;font-family:monospace}
input.t{padding:3px 5px;width:64px}input.t.w{width:100px}
#tasks th,#tasks td{padding:4px 4px}
#tasks input.t{width:50px;padding:3px 3px}#tasks input.t.w{width:86px}
#tasks select{padding:3px 3px}
.scroll{overflow-x:auto}
#log{font-size:12px;color:#666;margin-top:6px;white-space:pre-wrap}
</style></head><body>
<div class="card"><h2>ESP32-C3 Modbus 485 节点 <span id="mqtt" class="badge off">-</span>
<span id="pt" class="badge off">502</span></h2>
<div id="status">-</div></div>
<div class="card"><h2>485 通信参数 <span id="uartcur" style="font-size:12px;color:#666;font-weight:normal"></span></h2>
<table width="100%"><tr><th>波特率</th><th>数据位</th><th>校验</th><th>停止位</th><th style="text-align:right">操作</th></tr>
<tr><td><input id="baud" type="number" min="300" max="1000000" step="1" value="9600" style="width:110px"></td>
<td><select id="bits"><option selected>8</option><option>7</option><option>9</option></select></td>
<td><select id="parity"><option selected>N</option><option>E</option><option>O</option></select></td>
<td><select id="stop"><option selected>1</option><option>2</option></select></td>
<td style="text-align:right"><button onclick="saveUart()">应用（立即生效）</button></td></tr></table></div>
<div class="card"><h2>轮询数值</h2><table id="polls"><tr><th>任务</th><th>寄存器值</th><th>状态</th><th>更新(s)</th></tr></table></div>
<div class="card"><h2>轮询任务</h2>
<div class="scroll"><table id="tasks"></table></div>
<div id="funcinfo" style="margin-top:6px;font-size:12px;color:#666"></div>
<div style="margin-top:8px">
<button onclick="addTask()">添加任务</button>
<button onclick="saveTasks()">保存任务</button>
<button class="red" onclick="reboot()">重启节点</button></div></div>
<div class="card"><h2>协程管理</h2>
<table id="coros" width="100%"></table>
<div style="margin-top:8px;font-size:12px;color:#666">可用模块（上传 .py 后可启动，模板参考 task_template.py）</div>
<table id="files" width="100%"></table></div>
<div class="card"><h2>在线上传程序</h2>
<input type="file" id="file">
<br>保存为: <input id="fname" placeholder="main.py / xxx.py">
<button onclick="upload()">上传</button>
<div id="log"></div></div>
<script>
const $=id=>document.getElementById(id);
function log(m){$("log").textContent=m;}
async function refresh(){
  try{
    const r=await fetch('/api/state');const s=await r.json();
    $("mqtt").textContent="MQTT "+s.mqtt;$("mqtt").className="badge "+(s.mqtt=="connected"?"on":"off");
    $("pt").textContent=s.pt?"502 透传中":"502 空闲";$("pt").className="badge "+(s.pt?"on":"off");
    $("status").innerHTML="WiFi "+(s.wifi?"已连接":"离线")+" | IP "+(s.ip||"-")+
      " | 运行 "+s.uptime_s+"s | 内存 "+(s.mem_total/1024).toFixed(0)+"KB 用 "+s.mem_pct+"%"+
      " (剩 "+(s.mem_free/1024).toFixed(0)+"KB)";
    const u=s.uart||{};
    $("uartcur").textContent="当前: "+(u.baud||9600)+" "+(u.bits||8)+(u.parity||"N")+(u.stop||1);
    if(u.baud)$("baud").value=u.baud;
    if(u.bits)$("bits").value=u.bits;
    if(u.parity)$("parity").value=u.parity;
    if(u.stop)$("stop").value=u.stop;
    let h="";
    for(const k in s.polls){const p=s.polls[k];
      h+="<tr><td>"+k+"</td><td>"+(p.regs?p.regs.join(", "):"-")+"</td><td>"+
      (p.paused?"暂停":p.stopped?"已停止":p.ok?"正常":"失败")+"</td><td>"+p.ts+"</td></tr>";}
    if($("polls").rows.length>1)for(let i=$("polls").rows.length-1;i>0;i--)$("polls").deleteRow(i);
    $("polls").insertAdjacentHTML("beforeend",h);
    let ch="<tr><th>协程</th><th>类型</th><th style='text-align:right'>操作</th></tr>";
    const run=new Set(s.coros||[]);
    for(const c of ["mqtt","passthrough"]){
      const on=run.has(c);
      ch+="<tr><td>"+c+"</td><td>内置</td><td style='text-align:right'>"+
        (on?"<button data-action='stop' data-name='"+c+"'>停止</button>":"<span style='color:#999'>已停止 </span><button data-action='start' data-name='"+c+"'>启动</button>")+"</td></tr>";
      run.delete(c);
    }
    for(const c of run){
      let b="",tp="内置";
      if(c.startsWith("extra/")){tp="自定义";
        b="<button data-action='stop' data-name='"+c.slice(6)+"'>停止</button> <button data-action='restart' data-name='"+c.slice(6)+"'>重启</button>";}
      else if(c!="web"&&c!="poll")b="<button data-action='stop' data-name='"+c+"'>停止</button>";
      else b="<span style='color:#999'>核心</span>";
      ch+="<tr><td>"+c+"</td><td>"+tp+"</td><td style='text-align:right'>"+b+"</td></tr>";
    }
    $("coros").innerHTML=ch;
  }catch(e){}
}
const FUNCS=[[1,"01 读线圈"],[2,"02 读离散量"],[3,"03 读保持寄存器"],[4,"04 读输入寄存器"],
  [5,"05 写单线圈"],[6,"06 写单寄存器"],[15,"15 写多线圈"],[16,"16 写多寄存器"]];
function taskRow(t){
  const cv=t.conv||{};
  return "<tr><td><input class='t w' data-f='name' value='"+(t.name||"")+"'></td>"+
  "<td><input class='t n' data-f='slave' type='number' value='"+(t.slave==null?1:t.slave)+"'></td>"+
  "<td><select data-f='func'>"+FUNCS.map(function(a){return "<option value='"+a[0]+"'"+(t.func==a[0]?" selected":"")+">"+a[1]+"</option>";}).join("")+"</select></td>"+
  "<td><input class='t n' data-f='start' type='number' value='"+(t.start==null?0:t.start)+"'></td>"+
  "<td><input class='t n' data-f='qty' type='number' value='"+(t.qty==null?1:t.qty)+"'></td>"+
  "<td><input class='t n' data-f='interval_ms' type='number' value='"+(t.interval_ms==null?1000:t.interval_ms)+"'></td>"+
  "<td><input class='t' style='width:110px' data-f='value' value='"+(t.values?t.values.join(","):"")+"' placeholder='写任务用'></td>"+
  "<td><input data-f='conv' type='checkbox'"+(cv.enable?" checked":"")+"></td>"+
  "<td><input class='t n' data-f='scale' type='number' step='any' value='"+(cv.scale==null?"":cv.scale)+"'></td>"+
  "<td><input class='t n' data-f='offset' type='number' step='any' value='"+(cv.offset==null?"":cv.offset)+"'></td>"+
  "<td><input data-f='signed' type='checkbox'"+(cv.signed?" checked":"")+"></td>"+
  "<td><input data-f='enable' type='checkbox'"+(t.enable===false?"":" checked")+"></td>"+
  "<td><button data-action='delrow'>删</button></td></tr>";
}
async function loadTasks(){
  const r=await fetch('/api/cfg');const j=await r.json();
  let h="<tr><th>名称</th><th>从机</th><th>功能码</th><th>起始</th><th>数量</th><th>间隔ms</th><th>写入值</th><th>换算</th><th>换算×</th><th>偏置</th><th>有符号</th><th>启用</th><th>操作</th></tr>";
  for(const t of (j.tasks||[]))h+=taskRow(t);
  $("tasks").innerHTML=h;
  $("funcinfo").textContent="功能码: "+FUNCS.map(a=>a[0]+"="+a[1].slice(3)).join(" / ")+
    "；写任务(05/06)填单个值，(15/16)填逗号分隔多个值，读任务忽略；换算只对读功能码生效";}
function addTask(){
  $("tasks").insertAdjacentHTML("beforeend",
    taskRow({name:"task"+($("tasks").rows.length),slave:1,func:3,start:0,qty:1,interval_ms:1000}));}
async function saveTasks(){
  const tasks=[];
  for(const tr of $("tasks").rows){
    const g=f=>tr.querySelector("[data-f='"+f+"']");
    if(!g("name"))continue;
    const t={name:g("name").value.trim()||"task",
      slave:+g("slave").value||1,func:+g("func").value,
      start:+g("start").value||0,qty:+g("qty").value||1,
      interval_ms:+g("interval_ms").value||1000};
    const sc=g("scale").value.trim(),of=g("offset").value.trim();
    const vv=g("value").value.trim();
    if(vv!=="")t.values=vv.split(",").map(function(s){return +s.trim();});
    const cv={enable:g("conv").checked,signed:g("signed").checked,
      scale:sc===""?1:+sc,offset:of===""?0:+of};
    if(cv.enable||cv.signed||sc!==""||of!=="")t.conv=cv;  // signed 等勾选状态始终保留
    if(!g("enable").checked)t.enable=false;
    tasks.push(t);
  }
  const r0=await fetch('/api/cfg');const j=await r0.json();
  j.tasks=tasks;
  const r=await fetch('/config',{method:'POST',body:JSON.stringify(j)});
  log(await r.text());loadTasks();}
async function saveUart(){
  const r0=await fetch('/api/cfg');const j=await r0.json();
  j.uart={baud:+$("baud").value||9600,bits:+$("bits").value||8,
          parity:$("parity").value,stop:+$("stop").value};
  const r=await fetch('/config',{method:'POST',body:JSON.stringify(j)});
  log(await r.text());refresh();}
async function upload(){
  const f=$("file").files[0];const name=$("fname").value.trim();
  if(!f||!name){log("请选择文件并填写保存名");return;}
  const buf=await f.arrayBuffer();
  const r=await fetch('/upload?name='+encodeURIComponent(name),{method:'POST',body:buf});
  log(await r.text());refresh();}
async function coro(action,name){
  const r=await fetch('/coro/'+action+'?name='+name,{method:'POST'});
  log(await r.text());refresh();}
async function loadFiles(){
  const r=await fetch('/api/files');const fs=await r.json();
  let h="<tr><th>模块</th><th style='text-align:right'>操作</th></tr>";
  for(const f of fs){
    if(f=="main.py"||f=="boot.py")continue;
    h+="<tr><td>"+f+"</td><td style='text-align:right'><button data-action='start' data-name='"+f.slice(0,-3)+"'>启动</button></td></tr>";
  }
  $("files").innerHTML=h;}
async function reboot(){if(!confirm("确定重启节点？"))return;
  await fetch('/reboot',{method:'POST'});log("重启中...");}
refresh();setInterval(refresh,3000);loadTasks();loadFiles();
document.addEventListener("click",function(e){const b=e.target.closest("button[data-action]");if(!b)return;
  const a=b.getAttribute("data-action");
  if(a==="delrow"){b.closest("tr").remove();return;}
  coro(a,b.getAttribute("data-name"));});
</script></body></html>"""


def http_resp(code, ctype, body):
    return ("HTTP/1.0 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n\r\n"
            % (code, ctype, len(body))).encode() + body


def handle_request(method, path, body):
    global CONFIG, UART_RELOAD
    if method == "GET" and (path == "/" or path.startswith("/index")):
        return http_resp("200 OK", "text/html; charset=utf-8", HTML.encode())
    if method == "GET" and path == "/api/state":
        mem_free = gc.mem_free()
        mem_total = mem_free + gc.mem_alloc()
        st = {"wifi": w.isconnected(),
              "ip": w.ifconfig()[0] if w.isconnected() else "",
              "uptime_s": time.ticks_diff(time.ticks_ms(), BOOT) // 1000,
              "mqtt": mq_state, "pt": pt_client is not None,
              "mem_free": mem_free, "mem_total": mem_total,
              "mem_pct": round(100 * (mem_total - mem_free) / mem_total, 1),
              "uart": CONFIG.get("uart", {}), "polls": state["polls"],
              "coros": sorted(TASKS.keys()),
              "services": CONFIG.get("services") or {},
              "extras": CONFIG.get("extras") or []}
        return http_resp("200 OK", "application/json", json.dumps(st))
    if method == "GET" and path == "/api/files":
        fs = [f for f in os.listdir(".") if f.endswith(".py")]
        return http_resp("200 OK", "application/json", json.dumps(fs))
    if method == "GET" and path == "/api/cfg":
        return http_resp("200 OK", "application/json", json.dumps(CONFIG))
    if method == "POST" and path == "/config":
        try:
            c = json.loads(body.decode())
            if not isinstance(c.get("tasks"), list):
                raise ValueError("tasks must be a list")
            uc = c.get("uart")
            if uc is not None:
                b = int(uc.get("baud", 9600))
                if not (300 <= b <= 1000000):
                    raise ValueError("baud out of range")
                if int(uc.get("bits", 8)) not in (7, 8, 9):
                    raise ValueError("bits must be 7/8/9")
                if str(uc.get("parity", "N")).upper() not in ("N", "E", "O"):
                    raise ValueError("parity must be N/E/O")
                if int(uc.get("stop", 1)) not in (1, 2):
                    raise ValueError("stop must be 1/2")
            CONFIG = c
            save_cfg(CONFIG)
            apply_services()          # sync mqtt/passthrough/extras lifecycle
            if uc is not None:
                UART_RELOAD = True     # applied by poll_task under mb_lock
                return http_resp("200 OK", "text/plain", b"config saved, services+uart applied")
            return http_resp("200 OK", "text/plain", b"config saved, services applied")
        except Exception as e:
            return http_resp("400 Bad Request", "text/plain", ("bad config: %s" % e).encode())
    if method == "POST" and path.startswith("/coro/"):
        action = path[6:].split("?")[0]
        name = ""
        if "name=" in path:
            name = path.split("name=")[1].split("&")[0]
        if not name:
            return http_resp("400 Bad Request", "text/plain", b"missing name")
        if action == "stop":
            if name in ("web", "poll"):
                return http_resp("400 Bad Request", "text/plain", b"core task cannot be stopped")
            key = name if name in TASKS else ("extra/" + name if "extra/" + name in TASKS else name)
            ok, msg = kill(key)
            if ok:                    # persist so it stays stopped after reboot
                if name in ("mqtt", "passthrough"):
                    CONFIG.setdefault("services", {})[name] = False
                    save_cfg(CONFIG)
                elif key.startswith("extra/"):
                    CONFIG["extras"] = [x for x in (CONFIG.get("extras") or []) if x != name]
                    save_cfg(CONFIG)
            return http_resp("200 OK", "text/plain", ("%s: %s" % (name, msg)).encode())
        if action == "start":
            if name in ("web", "poll"):
                return http_resp("400 Bad Request", "text/plain", b"core task always running")
            if name in ("mqtt", "passthrough"):
                ok, msg = spawn(name, mqtt_task() if name == "mqtt" else passthrough_task())
                if ok:
                    CONFIG.setdefault("services", {})[name] = True
                    save_cfg(CONFIG)
            else:
                try:
                    ok, msg = spawn_extra(name)
                except Exception as e:
                    return http_resp("400 Bad Request", "text/plain", ("start fail: %s" % e).encode())
                if ok and name not in (CONFIG.get("extras") or []):
                    CONFIG.setdefault("extras", []).append(name)
                    save_cfg(CONFIG)
            return http_resp("200 OK", "text/plain", ("%s: %s" % (name, msg)).encode())
        if action == "restart":
            try:
                restart_extra(name)
            except Exception as e:
                return http_resp("400 Bad Request", "text/plain", ("restart fail: %s" % e).encode())
            return http_resp("200 OK", "text/plain", ("%s: restarted" % name).encode())
    if method == "POST" and path.startswith("/upload"):
        name = ""
        if "name=" in path:
            name = path.split("name=")[1].split("&")[0]
        # sanitize: keep filename-safe chars only
        safe = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._-"
        name = "".join(ch if ch in safe else "_" for ch in name)
        if not name or ".." in name or name.startswith("/"):
            return http_resp("400 Bad Request", "text/plain", b"bad filename")
        with open(name, "wb") as f:
            f.write(body)
        return http_resp("200 OK", "text/plain",
                         ("saved %s (%d bytes)%s" % (name, len(body),
                          " - reboot to apply" if name == "main.py" else "")).encode())
    if method == "POST" and path == "/reboot":
        machine.reset()
    return http_resp("404 Not Found", "text/plain", b"not found")


async def web_task():
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("", WEB_PORT))
    srv.listen(1)
    srv.setblocking(False)
    print("web: listening on", WEB_PORT)
    c = None
    buf = b""
    upf = None          # streaming upload: open file handle
    upleft = 0          # bytes of body still expected
    while True:
        try:            # catch-all: web_task must survive ANY error (incl MemoryError)
            if c is None:
                try:
                    c, a = srv.accept()
                    c.setblocking(False)
                    buf = b""
                    upf = None
                    upleft = 0
                except OSError:
                    pass
            if c is not None:
                chunk = None
                try:
                    chunk = c.recv(1024)
                    if chunk:
                        buf += chunk
                    else:
                        raise OSError(0)      # peer closed
                except OSError as e:
                    code = e.args[0] if e.args else 0
                    if code != 11:            # EAGAIN = idle
                        try:
                            c.close()
                        except OSError:
                            pass
                        c = None
                        buf = b""
                        upf = None
            if c is None:
                await asyncio.sleep_ms(20)
                continue
            if upf is None and b"\r\n\r\n" in buf:
                head, rest = buf.split(b"\r\n\r\n", 1)
                lines = head.decode().split("\r\n")
                parts = lines[0].split(" ")
                method, path = (parts[0], parts[1]) if len(parts) >= 2 else ("", "/")
                clen = 0
                for ln in lines[1:]:
                    if ln.lower().startswith("content-length:"):
                        try:
                            clen = int(ln.split(":", 1)[1].strip())
                        except ValueError:
                            clen = 0
                is_up = method == "POST" and path.startswith("/upload") and clen > 0
                if is_up and clen > 512:
                    # streaming mode: header parsed, body written straight to flash
                    safe = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._-"
                    name = path.split("name=")[1].split("&")[0] if "name=" in path else ""
                    name = "".join(ch if ch in safe else "_" for ch in name)
                    if not name or ".." in name:
                        c.setblocking(True)
                        try:
                            c.send(http_resp("400 Bad Request", "text/plain", b"bad filename"))
                        except OSError:
                            pass
                        try:
                            c.close()
                        except OSError:
                            pass
                        c = None
                        buf = b""
                    else:
                        upf = open(name, "wb")
                        n = min(len(rest), clen)
                        upf.write(rest[:n])
                        upleft = clen - n
                        buf = rest[clen:] if len(rest) > clen else b""
                elif len(rest) >= clen:
                    body = rest[:clen]
                    try:
                        resp = handle_request(method, path, body)
                    except Exception as e:
                        print("web: handler err", e)
                        resp = http_resp("500 Error", "text/plain", b"server error")
                    c.setblocking(True)
                    try:
                        c.send(resp)
                    except OSError:
                        pass
                    try:
                        c.close()
                    except OSError:
                        pass
                    c = None
                    buf = b""
            elif upf is not None and buf:
                n = min(len(buf), upleft)
                upf.write(buf[:n])
                upleft -= n
                buf = buf[n:]
                if upleft <= 0:
                    upf.close()
                    upf = None
                    gc.collect()
                    c.setblocking(True)
                    try:
                        c.send(http_resp("200 OK", "text/plain",
                                         ("saved, %d KB free - reboot to apply main.py"
                                          % (gc.mem_free() // 1024)).encode()))
                    except OSError:
                        pass
                    try:
                        c.close()
                    except OSError:
                        pass
                    c = None
                    buf = b""
        except Exception as e:
            print("web: loop err", e)
            if upf is not None:
                try:
                    upf.close()
                except Exception:
                    pass
            upf = None
            buf = b""
            if c is not None:
                try:
                    c.close()
                except Exception:
                    pass
                c = None
        await asyncio.sleep_ms(20)


async def main():
    spawn("poll", poll_task())
    apply_services()
    await web_task()


asyncio.run(main())
