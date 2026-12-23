# sniff_capture.py - STANDALONE raw 485 bus capture (run via mpremote, installs nothing).
#
#   python -m mpremote connect COM3 run sniff_capture.py
#
# mpremote soft-resets the board (main.py services stop!), runs this script
# exclusively, then drops to REPL. Flash keeps only cap_raw.json (the result);
# reflash/reset the board afterwards to bring the normal node back.
#
# Captures RAW bytes from the 485 bus UART (receive-only, never transmits)
# for CAP_SECONDS, grouping bytes into segments closed by a >=30ms idle gap.
# Result saved to flash as cap_raw.json = {"cap": [{"t": "<s>", "hex": "<..>"}]}
# Decode on PC with:  python parse_capture.py --file cap_raw.json
import json
import time
from machine import UART

CAP_SECONDS = 30          # capture duration
IDLE_MS = 30              # close a segment after this idle gap
MAX_SEG = 1500            # force-commit a segment at this many bytes
OUT_FILE = "cap_raw.json"

uart = UART(1, baudrate=9600, tx=5, rx=6, timeout=10, rxbuf=2048)

t0 = time.ticks_ms()
cap = []
seg = ""
last_rx = time.ticks_ms()

while time.ticks_diff(time.ticks_ms(), t0) < CAP_SECONDS * 1000:
    chunk = uart.read(512)
    now = time.ticks_ms()
    if chunk:
        if seg == "":
            seg_t = time.ticks_diff(now, t0) / 1000
        seg += chunk.hex()
        last_rx = now
        if len(seg) >= MAX_SEG * 2:
            cap.append({"t": "%.3f" % seg_t, "hex": seg})
            seg = ""
    elif seg and time.ticks_diff(now, last_rx) >= IDLE_MS:
        cap.append({"t": "%.3f" % seg_t, "hex": seg})
        seg = ""

if seg:
    cap.append({"t": "%.3f" % seg_t, "hex": seg})

with open(OUT_FILE, "w") as f:
    json.dump({"cap": cap}, f)

total = sum(len(s["hex"]) for s in cap)
print("capture done: %d segments, %d raw bytes -> %s" % (len(cap), total // 2, OUT_FILE))
