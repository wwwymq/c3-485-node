# sniff_capture.py - STANDALONE raw 485 bus capture (run via mpremote, installs nothing).
#
#   python -m mpremote connect COM3 run sniff_capture.py
#
# mpremote soft-resets the board (main.py services stop!), runs this script
# exclusively, then drops to REPL. Flash keeps only cap_raw.json (the result);
# reflash/reset the board afterwards to bring the normal node back.
#
# Continuous mode: captures in CAP_SECONDS batches, appends to cap_raw.json,
# loops until either:
#   - a file named cap_stop exists on flash   (PC: mpremote cp stop.file :cap_stop)
#   - or MAX_BYTES raw captured / MAX_SECONDS elapsed.
#
# Captures RAW bytes from the 485 bus UART (receive-only, never transmits),
# grouping bytes into segments closed by a >=30ms idle gap.
# Result: cap_raw.json = {"cap": [{"t": "<s>", "hex": "<..>"}, ...]}
# Decode on PC with:  python parse_capture.py --file cap_raw.json
import json
import os
import time
from machine import UART

CAP_SECONDS = 30          # batch duration
IDLE_MS = 30              # close a segment after this idle gap
MAX_SEG = 1500            # force-commit a segment at this many bytes
MAX_BYTES = 200000        # stop after this many raw bytes total
MAX_SECONDS = 600         # stop after this many seconds total
OUT_FILE = "cap_raw.json"

uart = UART(1, baudrate=9600, tx=5, rx=6, timeout=10, rxbuf=2048)

cap = []
total_bytes = 0
t_start = time.ticks_ms()
batch = 0
seg = ""
seg_t = 0.0


def capture_batch():
    """one CAP_SECONDS window -> appends segments to cap, returns raw bytes count"""
    global seg
    n = 0
    t0 = time.ticks_ms()
    last_rx = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < CAP_SECONDS * 1000:
        chunk = uart.read(512)
        now = time.ticks_ms()
        if chunk:
            if seg == "":
                seg_t = time.ticks_diff(now, t_start) / 1000
            seg += chunk.hex()
            last_rx = now
            if len(seg) >= MAX_SEG * 2:
                cap.append({"t": "%.3f" % seg_t, "hex": seg})
                n += len(seg) // 2
                seg = ""
        elif seg and time.ticks_diff(now, last_rx) >= IDLE_MS:
            cap.append({"t": "%.3f" % seg_t, "hex": seg})
            n += len(seg) // 2
            seg = ""
    if seg:
        cap.append({"t": "%.3f" % seg_t, "hex": seg})
        n += len(seg) // 2
        seg = ""
    return n


while True:
    got = capture_batch()
    batch += 1
    total_bytes += got
    with open(OUT_FILE, "w") as f:
        json.dump({"cap": cap}, f)
    print("batch#%d +%d bytes, total %d bytes, %d segments"
          % (batch, got, total_bytes, len(cap)))
    if "cap_stop" in os.listdir():
        print("stop file found -> done")
        break
    if total_bytes >= MAX_BYTES or time.ticks_diff(time.ticks_ms(), t_start) >= MAX_SECONDS * 1000:
        print("limit reached -> done")
        break

print("capture finished: %d segments, %d bytes -> %s" % (len(cap), total_bytes, OUT_FILE))
