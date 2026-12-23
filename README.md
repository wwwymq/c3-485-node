# ESP32-C3 Modbus RTU 485 节点（MicroPython 版）

WiFi 485 网关 + 轮询采集节点：一台 ESP32-C3 SuperMini 同时提供三种接入方式——
**WebUI 控制台（:80）**、**Modbus TCP 透传（:502）**、**MQTT 数据发布**，互斥共用一根 RS485 总线。

- 节点控制台：<http://172.16.9.160/>
- 车间看板：<http://172.16.8.103:8080/dashboard.html>（树莓派托管）

---

## 1. 硬件

### 1.1 主控与接线（已实测验证）

| 项目 | 说明 |
|---|---|
| 主控 | ESP32-C3 SuperMini，MicroPython v1.29.0（ESP32_GENERIC_C3） |
| 485 收发 | MAX485 模块（手动方向控制） |
| DI（发送） | → GPIO5（UART1 TX） |
| RO（接收） | → GPIO6（UART1 RX，rxbuf=1024） |
| DE（方向） | → GPIO4，高电平发送 |
| RE | 直接接地（常收） |
| 板载 LED | GPIO8（低电平点亮），485 总线每次收发点亮一瞬——轮询任务与透传帧共用指示，灯闪即总线活动 |
| 供电 | 3V3 |
| 串口参数 | UART1，默认 9600 8N1；波特率 300~1000000、数据位 7/8/9、校验 N/E/O、停止位 1/2，WebUI 在线修改热生效 |

### 1.2 已接入设备：无纸记录仪（四通道）

- 从机地址 1，9600 8N1
- **FC04** 读 reg 0~3：四通道瞬时值，INT16 有符号，精度 0.1（如 ch4 原始值 -500 → -50.0）
- **FC03** reg 144：小数点位配置寄存器
- 任务模板 `rec_meas`（slave=1, func=4, start=0, qty=4, interval=2000ms）；
  如需直接显示工程量：勾选「有符号」+ 换算× 0.1

### 1.3 调试设备

- USB-485 转换器（COM4，可拔）+ PC 从机仿真器 `modbus_slave_sim.py`
- 节点 USB 直连（COM3，USB-Serial-JTAG，REPL/救砖用）
- 串口号已从 COM42/43 改小为 COM3/4（设备管理器高级设置，兼容不认高 COM 号的软件）

---

## 2. 技术路线

### 2.1 演进决策

| 阶段 | 方案 | 结论 |
|---|---|---|
| ① | ESP-IDF C 版本（`c3-modbus485-node/`，保留备查） | 逻辑正确但迭代成本高 |
| ② | 把 IDF 逻辑做"必要功能"移植 | 放弃 |
| ③ | **直接用 MicroPython + asyncio 协程**（`mp_main.py` 固件 + `index.html` 界面，当前正式版） | 固件与 UI 分离、在线更新、AI 可生成模块 |

### 2.2 运行时架构（mp_main.py，单文件 ~35KB）

固件 `mp_main.py`（~29KB）与界面 `index.html` 分离：UI 文件在**开机时一次性读入内存**（版本配对、无每请求 I/O），
文件缺失时自动启用内置降级页（含上传表单可自救）。Python 字符串转义问题从此不存在，JS 可独立校验。

`asyncio.run(main())` 启动四个协程，全部通过 `mb_lock`（asyncio.Lock）互斥访问 485：

| 协程 | 职责 | 生命周期 |
|---|---|---|
| `web_task`（poll 常驻） | HTTP 控制台 + REST API | 核心协程，不可停 |
| `poll_task` | 遍历 `config.tasks` 表执行轮询，结果存 `state.polls` 并发 MQTT | 核心协程，参数在表格改 |
| `mqtt_task` | 原生 socket MQTT 3.1.1，30s 心跳，断线自动重连 | 可停止/启动，持久化 |
| `passthrough_task` | TCP:502 ↔ 485 透传（单客户端） | 可停止/启动，持久化 |
| `extra/<模块名>` | 用户上传的自定义协程 | 独立启停/重启/热重载 |

**轮询任务 vs 自定义协程**：前者是表格里的声明式配置，由内置 `poll_task` 统一执行，
只能表达"定时读寄存器→换算→发布"；后者是独立 Python 代码模块，自持锁、自算周期、
可写寄存器、可做联动/报警逻辑。能用任务表表达的优先用任务表，表达不了的才写 extra 模块。

### 2.3 关键实现细节

- **Modbus RTU**：FC01/02（线圈/离散量）、FC03/04（保持/输入寄存器）、FC05/06（写）。
  `mb_exchange()`：先冲洗 echo 2ms 静默 → sleep 30ms → 接收窗自适应 `max(60, want*2+80)ms`
  → CRC16 滑动窗口清洗分帧
- **透传让路**：502 有客户端时 `poll_task` 自动暂停（透传低延迟优先）
- **UART 热重配**：WebUI 改 485 参数置 `UART_RELOAD` 标志，由 poll_task 持锁后 `u.init()` 热生效，无需重启
- **Web 上传流式写盘**：请求头解析后边收边写 flash，32KB 文件不在 RAM 攒缓冲；
  整个 web_task 有兜底异常保护，任何错误（含 MemoryError）不会杀死协程
- **HTML 是非 raw 三引号字符串**：JS 内嵌引号必须用 `&quot;` 或事件委托
  （按钮统一 `data-action`/`data-name` 属性 + 文档级 click 分发）

---

## 3. 网络环境

| 项目 | 值 |
|---|---|
| WiFi | EMTEK（强制门户），静态 IP `172.16.9.160/22`，网关/DNS `172.16.8.103` |
| MQTT Broker | 树莓派 mosquitto `172.16.8.103:1883`(TCP) / `:9001`(WebSocket) |
| MQTT 账号 | `modbus` / `Mb485Node2026` |
| 节点 ClientID | 板 MAC（12 位 hex） |
| 看板 | 树莓派 `~/dashboard/`，systemd `dashboard.service`，端口 8080，零 CDN 依赖（mqtt.min.js、chart.umd.min.js 本地化） |

---

## 4. 操作接口

### 4.1 WebUI 控制台（http://172.16.9.160/）

页面卡片从上到下：**状态栏**（WiFi/IP/运行时长/内存）→ **485 通信参数**（表格，立即生效）
→ **轮询数值**（3s 自动刷新）→ **轮询任务**（12 列表格编辑器，窄屏横向滚动）
→ **协程管理**（内置服务启停/重启；可用模块表含**运行状态**与**自启动开关**——
勾选即写入 `config.extras` 开机自动运行，取消即停止并移除）→ **在线上传程序**。

任务编辑器列：名称 / 从机 / 功能码 / 起始 / 数量 / 间隔ms / **写入值** / **换算**(使能勾选) /
**换算×**(scale) / **偏置**(offset) / **有符号**(signed) / 启用 / 操作。
保存规则：`conv={enable,scale,offset,signed}`，signed 勾选始终保留；
换算计算为 `值 = 原始值 × scale + offset`（原始值先按有符号解析）。

**支持的功能码**（下拉带中文提示，表格下方有说明行）：

| 功能码 | 名称 | 数量上限 | 说明 |
|---|---|---|---|
| 01 | 读线圈 | 2000 | 返回 0/1 列表 |
| 02 | 读离散量 | 2000 | 返回 0/1 列表 |
| 03 | 读保持寄存器 | 125 | 支持换算 |
| 04 | 读输入寄存器 | 125 | 支持换算 |
| 05 | 写单线圈 | 1 | 写入值 0/1（0xFF00/0x0000） |
| 06 | 写单寄存器 | 1 | 支持 -32768~32767（负数自动转 16 位补码） |
| 15 | 写多线圈 | 1968 | 写入值逗号分隔，LSB 先行打包 |
| 16 | 写多寄存器 | 123 | 写入值逗号分隔，按 16 位大端打包 |

写任务（05/06/15/16）在"写入值"列填值，按 `interval_ms` 周期执行并回读回显校验；
轮询数值显示 `ok` 表示写入成功（从机回显与请求一致才判定成功）；
换算（scale/offset/signed）只对读功能码生效。

### 4.2 HTTP API

| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/help`（同 `/api/help`） | **AI/机器可读自助操作说明**（text/plain）：全部接口、任务字段、MQTT 命令格式、TCP502 用法、AI 操作守则。陌生会话访问此地址即可了解设备 |
| GET | `/api/state` | 运行状态：wifi/ip/uptime/mqtt/pt/mem/polls/coros/services/extras |
| GET | `/api/cfg` | 完整配置（config.json 内容） |
| GET | `/api/files` | flash 上 `.py` 文件列表 |
| POST | `/config` | 整体保存配置（校验 tasks 结构 + uart 范围），自动同步协程生命周期与 UART |
| POST | `/upload?name=xxx.py` | 上传文件（流式写盘）；传 `main.py` 后需重启生效 |
| POST | `/coro/start?name=` | 启动协程（内置 mqtt/passthrough 或 extra 模块） |
| POST | `/coro/stop?name=` | 停止协程（同时更新持久化配置） |
| POST | `/coro/restart?name=xxx` | 热重载 extra 模块（sys.modules 重载后重新 spawn） |
| POST | `/reboot` | 重启节点（连接会直接断开，属正常） |

### 4.3 MQTT 接口

| Topic | 方向 | 载荷 | 说明 |
|---|---|---|---|
| `modbus/node/<mac>/data/<任务名>` | 发布 | `{"regs":[v1,v2,...]}` | 每个轮询任务一个 topic，已换算后的值 |
| `modbus/node/<mac>/status` | 发布 | `{"online":true}` | 在线状态 |
| `modbus/node/<mac>/cmd` | **订阅** | JSON 文本或纯文本 | 远程命令；回执发布至 `cmd/ack` |

**cmd 命令格式**（QoS0，重连后自动重新订阅）：

- `{"action":"ping"}` → 回执 `pong`
- 纯文本 → 回执 `echo:<原文>`
- `{"action":"coro","op":"start|stop|restart","name":"xxx"}` → 启停/重启内置服务（mqtt/passthrough）
  或自定义协程（extras 清单同步持久化），回执执行结果

本机测试工具：`python mqtt_test_client.py roundtrip modbus/node/<mac>/cmd '{"action":"ping"}'`
（零依赖原始 socket 客户端，支持 pub / sub / roundtrip 三种模式）

看板通过 WebSocket(9001) 订阅 `modbus/node/#` 实时刷新 + 历史曲线。
节点控制台的「MQTT 发布绑定」卡片实时列出全部绑定关系：
系统上线通知、每个轮询任务的 data topic（`{"regs":[...]}`）、
以及自定义协程写入 `state.polls` 的数据项（标注"协程写入"，topic 显示其真实发布地址；
纯自定义发布的协程显示"自定义 / 模块内 mq_pub() 决定"）。

### 4.4 TCP 502 透传

任意 Modbus 主站工具直连 `172.16.9.160:502`，原始 RTU 帧双向透传到 485 总线，
无需 USB-485 即可调试总线上任意从机。客户端连接期间内置轮询自动暂停。

### 4.5 PC 侧工具

```bash
# PC 当 Modbus 从机（接 USB-485 时）
python modbus_slave_sim.py COM4 [baud] [parity]

# 本地透传主站工具（走 TCP 502，无需串口）
python pc_modbus_master.py read  1 4 0 4      # 读保持寄存器
python pc_modbus_master.py iread 1 3 0 8      # 读输入寄存器
python pc_modbus_master.py wreg  1 6 100 123  # 写单寄存器
python pc_modbus_master.py coils/din/wcoil ... # 线圈/离散量/写线圈

# 485 总线被动监听 - 方式一：USB-485 转换器并到 A/B 总线（COM4，只收不发）
python serial_sniffer.py COM4 9600           # 全总线流量实时解码，写 bus_capture.log

# 485 总线被动监听 - 方式二：ESP32 节点自身抓包（无需 USB-485，固件零污染）
python -m mpremote connect COM3 run sniff_capture.py    # 软复位→抓 30s 原始字节→存设备 cap_raw.json
python -m mpremote connect COM3 cp :cap_raw.json ./cap_raw.json
python parse_capture.py --file cap_raw.json             # PC 离线解码（CRC 扫描 + REQ/RESP 配对）
python -m mpremote connect COM3 reset                   # 结束后重启恢复正常节点服务
# 抓包期间节点 Web/轮询暂停（软复位）；可另开 PC 主站（bus_ping.py COM4）制造流量
python bus_ping.py COM4 5                               # 临时主站：向从机1 连发 N 个 FC04

# 透传桥接 / 抓包工具 serial_tcp_bridge.py（两种模式）
# ① TCP 抓包代理（无需驱动，立即可用）：本机软件连 localhost:5021，帧全记录
python serial_tcp_bridge.py proxy 5021 172.16.9.160 502
# ② 虚拟串口（需先装 com0com 空调制解调驱动；方案已弃用，且 COM3/COM4 现已被实体设备占用）：
#    软件打开虚拟口，桥接脚本占另一口转发到节点
python serial_tcp_bridge.py com COM4 172.16.9.160 502
# 输出：时间戳 + 方向 + hex + RTU 解码（从机/功能码/寄存器数），同步写入 modbus_capture.log
```

**虚拟串口要点**：com0com 安装后用 `setupc` 命令管理端口对
（`setupc list` 查看、`setupc install 0 COM20 COM21` 新建一对）。
桥接脚本对节点 TCP 断线自动重连；代理模式同一时间一个客户端（与节点透传单客户端一致）。

---

## 5. 配置文件 config.json（flash 根目录）

```json
{
  "uart":   {"baud": 9600, "bits": 8, "parity": "N", "stop": 1},
  "tasks": [
    {"name": "rec_meas", "slave": 1, "func": 4, "start": 0, "qty": 4,
     "interval_ms": 2000,
     "conv": {"enable": true, "scale": 0.1, "offset": 0, "signed": true},
     "enable": true}
  ],
  "services": {"mqtt": true, "passthrough": true},
  "extras": ["extra_demo"]
}
```

- `services`（mqtt/passthrough）与 `extras`（自定义协程自启动清单）由协程管理界面自动维护，
  重启后按此恢复；协程表中自定义协程标注「自启动/手动」
- `conv` 缺省时按原始值发布；`enable:false` 时仅 signed 解析生效
- WebUI 修改任意卡片都走 `POST /config` 全量保存，无需手工编辑

---

## 6. 自定义协程开发（AI 生成规范，参考 task_template.py）

上传 `xxx.py` 后在协程管理点「启动」。加载器约定：

1. 必须提供 `async def run()` 入口（死循环，循环体内**必须 await** 让出调度）
2. 访问 485 必须持有 `mb_lock`：`async with mb_lock: d = mb_exchange(req)`
3. 系统注入的辅助对象（直接当模块全局变量用）：
   `mb_lock` / `build_req(task)` / `parse_resp(req,data)` / `mb_exchange(data)` /
   `mq_pub(topic,payload)` / `state` / `topic`(已剥 /data 后缀) / `stopic` / `conv_regs` / `crc16`
4. 修改模块代码后用「重启」按钮热重载，无需重启节点
5. 示例见 `extra_demo.py`（定时读寄存器 + 自定义 topic 发布）

---

## 7. 部署与运维

### 7.1 固件更新（首选 Web，免 USB）

1. WebUI「在线上传程序」选文件，保存名填 `main.py` → 上传
2. 点「重启节点」（或 POST /reboot）

> 改界面只需上传 `index.html` 后重启；改固件逻辑上传 `main.py`。两者都上传后再重启一次即可。

命令行等价：

```bash
python -c "import urllib.request; urllib.request.urlopen(
  'http://172.16.9.160/upload?name=main.py',
  data=open('mp_main.py','rb').read(), timeout=60)"
```

### 7.2 USB 救砖（Web 挂了才用）

```bash
python -m mpremote connect COM3 cp mp_main.py :main.py
python -m mpremote connect COM3 reset
```

注意：打开 COM3 会触发 USB-Serial-JTAG 复位；REPL 注入需等 `>>>` 提示符且单会话独占。

### 7.3 刷 MicroPython 底层固件

`mp_c3.bin` = MicroPython v1.29.0 (ESP32_GENERIC_C3)，
`esptool.py --chip esp32c3 write_flash 0x0 mp_c3.bin`

### 7.4 已知坑（踩过并修复）

| 问题 | 处理 |
|---|---|
| WebUI 全白 | HTML 非 raw 字符串中 `\"` 被 Python 吃掉 → `&quot;` / 事件委托 |
| 勾选保存丢失 | conv 整体收集 `{enable,scale,offset,signed}`，signed 必保留 |
| 32KB 上传 web 假死 | 全量攒 RAM 抛 MemoryError 杀死 web_task → 流式写盘 + 兜底异常 |
| COM4 消失 | USB-485 被拔 → 改走 TCP 502 透传调试 |
| 看板连不上 | CDN 被墙 → mqtt.js/chart.js 全部本地化并部署树莓派 |
| topic 带 /data 后缀 | extra 模块注入时已剥掉，直接拼任务名 |

---

## 8. 代码索引

| 文件 | 说明 |
|---|---|
| `mp_main.py` | 正式固件（驱动+协议+四协程+HTTP 服务） |
| `index.html` | WebUI 界面（上传到节点 flash 根目录，开机读入） |
| `task_template.py` | AI 生成自定义协程的模板（含约定注释） |
| `extra_demo.py` | 模板示例任务 |
| `modbus_slave_sim.py` | PC Modbus RTU 从机仿真器 |
| `serial_sniffer.py` | 485 总线被动监听（USB-485 并接总线），REQ/RESP 精确分帧 + RTU 解码 |
| `serial_tcp_bridge.py` | 透传桥接/抓包：TCP 抓包代理（免驱动）与 com0com 虚拟串口两种模式 |
| `pc_modbus_master.py` | 本地透传主站工具（TCP 502） |
| `dashboard.html`(+js) | 车间 MQTT 看板（树莓派 :8080） |
| `mp_c3.bin` | MicroPython v1.29.0 底层固件 |
| `c3-modbus485-node/` | 早期 IDF 版本（保留备查，未使用） |
| `.workbuddy/memory/` | 逐日工作日志 |
