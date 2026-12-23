# bus_ping.py - minimal PC-side Modbus master for bus capture testing.
# Sends N FC04 requests to slave 1 (recorder) via the USB-485 adapter.
#   python bus_ping.py COM4 [count]
import sys
import time

import serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM4"
n = int(sys.argv[2]) if len(sys.argv) > 2 else 5


def crc16(d):
    c = 0xFFFF
    for b in d:
        c ^= b
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
    return c


req = bytes([1, 4, 0, 0, 0, 4])
c = crc16(req)
req += bytes([c & 0xFF, c >> 8])
print("master on", port, "req:", req.hex())

s = serial.Serial(port, 9600, timeout=0.5)
s.reset_input_buffer()
ok = 0
for i in range(n):
    s.write(req)
    time.sleep(0.05)
    r = s.read(64)
    print("#%d RESP: %s" % (i + 1, r.hex() if r else "(no response)"))
    ok += bool(r)
    time.sleep(0.7)
print("%d/%d responses" % (ok, n))
