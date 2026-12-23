# 示例：按 task_template.py 约定生成的自定义轮询任务
# 功能：每 5s 读从机 1 的 reg0-3，scale=0.1 转换后发布 MQTT 并同步 WebUI
import asyncio
import time

NAME = "custom_demo"
TARGET = {"slave": 1, "func": 3, "start": 0, "qty": 4}
INTERVAL_MS = 5000
CONV = {"scale": 0.1, "offset": 0, "signed": False}
MQ_SUFFIX = "/data/custom_demo"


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
                    async with mb_lock:
                        d = mb_exchange(req)
                    regs = parse_resp(req, d)
                    if regs is not None:
                        regs = conv_regs({"conv": CONV}, regs)
                        mq_pub(topic + MQ_SUFFIX,
                               '{"regs":[' + ",".join(str(v) for v in regs) + "]}")
                state["polls"][NAME] = {
                    "regs": regs, "ok": regs is not None,
                    "ts": time.ticks_diff(time.ticks_ms(), BOOT) // 1000}
            await asyncio.sleep_ms(100)
    except asyncio.CancelledError:
        state["polls"].pop(NAME, None)
        print(NAME + ": stopped")
