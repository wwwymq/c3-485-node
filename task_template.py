# ============================================================
# 自定义轮询任务模板（AI 生成新轮询协程时，以本文件为唯一参考）
# ============================================================
# 【加载器约定】main.py 按以下规则挂载本类模块：
#
#   1. 必须提供模块级 async def run() —— 加载器会 create_task(run())
#   2. 文件名即任务名：上传 mytask.py 后协程名是 "extra/mytask"
#   3. 以下辅助对象由加载器自动注入模块命名空间，直接使用即可：
#        mb_lock      asyncio.Lock   485 总线互斥锁（事务必须持有）
#        build_req(t) dict->bytes    按 {"slave","func","start","qty"} 组 RTU 请求帧
#        mb_exchange(frame) bytes->bytes 发送并收应答（内含 DE 控制/回声冲洗/CRC 帧清洗）
#        parse_resp(req, d) list|None 解析应答 -> 寄存器/线圈列表（异常应答返回 None）
#        conv_regs(t, regs) list      按 {"scale","offset","signed"} 转换数值
#        mq_pub(topic, s)  bool      发布 MQTT（断线返回 False，不抛异常）
#        state        dict           共享状态，state["polls"][名字] 会显示在 WebUI
#        topic        str            "modbus/node/<mac>"，自己加后缀分 topic
#        BOOT         int            上电时刻 ticks（配合 uptime 计算）
#        crc16(d)     int            Modbus CRC16
#   4. 485 总线事务模板（必须遵守，否则会和内置轮询/透传打架）：
#        async with mb_lock:
#            d = mb_exchange(req)
#   5. 循环体必须至少 await 一次（推荐 await asyncio.sleep_ms(100)），
#      否则既无法被取消，也会饿死其他协程
#   6. 被停止时会收到 asyncio.CancelledError：
#      在 except 里释放自己打开的 socket/文件/引脚，然后 return（不要 re-raise）
#   7. 想在 WebUI"轮询数值"表显示：state["polls"]["名字"] = {"regs":[...], "ok":bool, "ts":上电秒}
#   8. 生命周期管理：
#        - WebUI"协程管理"里点 启动/停止/重启（重启会重新 import 最新代码）
#        - 写进 config.json 的 "extras": ["文件名不带.py"] → 开机自动启动
#   9. 功能码：3/4 读寄存器，1/2 读线圈/离散量；写单寄存器(FC06)自己组帧：
#        body = bytes([slave, 6]) + struct.pack(">HH", reg, val)
#        frame = body + bytes([crc16(body) & 0xFF, crc16(body) >> 8])
# ============================================================
import asyncio
import time

# ---- 本任务的参数（AI 生成时按需求修改这部分和 run() 主体）----
NAME = "custom_demo"                      # 任务名（WebUI 表格/MQTT 后缀用）
TARGET = {"slave": 1, "func": 3, "start": 0, "qty": 4}
INTERVAL_MS = 5000                        # 轮询周期
CONV = {"scale": 0.1, "offset": 0, "signed": False}   # 数据转换（可省略）
MQ_SUFFIX = "/data/" + NAME


async def run():
    print(NAME + ": started")
    last = 0
    try:
        while True:
            now = time.ticks_ms()
            if time.ticks_diff(now, last) >= INTERVAL_MS:
                last = now
                regs = None
                req = build_req(TARGET)
                if req is not None:
                    async with mb_lock:            # 485 总线互斥
                        d = mb_exchange(req)
                    regs = parse_resp(req, d)
                    if regs is not None:
                        regs = conv_regs({"conv": CONV}, regs)
                        mq_pub(topic + MQ_SUFFIX,
                               '{"regs":[' + ",".join(str(v) for v in regs) + "]}")
                # 同步到 WebUI 轮询数值表
                state["polls"][NAME] = {
                    "regs": regs, "ok": regs is not None,
                    "ts": time.ticks_diff(time.ticks_ms(), BOOT) // 1000}
            await asyncio.sleep_ms(100)            # 必须有 await
    except asyncio.CancelledError:
        # 清理自己的资源（示例没有打开额外资源）
        state["polls"].pop(NAME, None)
        print(NAME + ": stopped")
        # 这里 return（隐式），不要 re-raise CancelledError
