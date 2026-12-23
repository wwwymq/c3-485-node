"""Inject a raw-UART test snippet into MicroPython REPL and capture output."""
import sys
import time
import serial

PORT = sys.argv[1] if len(sys.argv) > 1 else 'COM42'
DUR = int(sys.argv[2]) if len(sys.argv) > 2 else 30

CODE = r'''
import time, socket, struct, network
from machine import UART, Pin

SSID, PWD = "EMTEK", "emtek300938"
BROKER = ("172.16.8.103", 1883)
USER, PWD_MQ = "modbus", "Mb485Node2026"

def enc_len(n):
    out = b""
    while True:
        b = n % 128; n //= 128
        if n: b |= 0x80
        out += bytes([b])
        if not n: return out

w = network.WLAN(network.STA_IF)
w.active(True)
w.ifconfig(("172.16.9.160", "255.255.252.0", "172.16.8.103", "172.16.8.103"))
w.connect(SSID, PWD)
t0 = time.ticks_ms()
while not w.isconnected() and time.ticks_diff(time.ticks_ms(), t0) < 20000:
    time.sleep_ms(300)
print("wifi:", w.isconnected(), w.ifconfig()[0])
if not w.isconnected():
    raise SystemExit

mac = "".join("%02x" % b for b in w.config("mac"))
topic = "modbus/node/%s/data" % mac

s = socket.socket(); s.settimeout(5)
s.connect(BROKER)
vh = b"\x00\x04MQTT\x04\xC2" + struct.pack(">H", 60)
pl = struct.pack(">H", len(mac)) + mac.encode()
pl += struct.pack(">H", len(USER)) + USER.encode() + struct.pack(">H", len(PWD_MQ)) + PWD_MQ.encode()
s.send(b"\x10" + enc_len(len(vh) + len(pl)) + vh + pl)
ack = s.recv(4)
print("connack:", ack.hex())
if ack[:2] != b"\x20\x02":
    raise SystemExit

def pub(topic, payload):
    p = struct.pack(">H", len(topic)) + topic.encode() + payload.encode()
    s.send(b"\x30" + enc_len(len(p)) + p)

u = UART(1, baudrate=9600, tx=5, rx=6, timeout=10)
de = Pin(4, Pin.OUT); de.value(0)
req = bytes([1, 3, 0, 0, 0, 8, 0x44, 0x0C])
pub("modbus/node/%s/status" % mac, '{"online":true}')
for i in range(12):
    u.read(300)          # flush anything pending
    de.value(1)
    u.write(req)
    while not u.txdone():
        pass
    de.value(0)
    # flush self-echo until 2ms of silence (echo gaps ~1.04ms, reply gap >=3.5ms)
    last = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), last) < 2:
        if u.read(64):
            last = time.ticks_ms()
    time.sleep_ms(40)
    # accumulate reply until full frame (21 bytes) or 50ms of silence
    d = b""
    t_last = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t_last) < 50:
        c = u.read(64)
        if c:
            d += c
            t_last = time.ticks_ms()
        if len(d) >= 21:
            break
    if len(d) == 21 and d[1] == 3 and d[2] == 16:
        regs = [(d[3 + j*2] << 8) | d[4 + j*2] for j in range(8)]
        pub(topic, '{"reg":[' + ",".join(str(v) for v in regs) + "]}")
        print(i, "OK", regs)
    else:
        print(i, "rx:", d.hex() if d else None)
    time.sleep_ms(800)
print("DONE")
'''

ser = serial.Serial(PORT, 115200, timeout=0.2)
time.sleep(0.5)
ser.reset_input_buffer()
# interrupt anything running, enter paste mode
ser.write(b'\r\x03\x03')
time.sleep(0.6)
ser.reset_input_buffer()
ser.write(b'\x05')  # Ctrl-E paste mode
time.sleep(0.3)
ser.write(CODE.encode())
ser.write(b'\x04')  # Ctrl-D run
ser.timeout = 0.5

t0 = time.time()
buf = b''
while time.time() - t0 < DUR:
    chunk = ser.read(4096)
    if chunk:
        buf += chunk
        sys.stdout.write(chunk.decode(errors='replace'))
        sys.stdout.flush()
ser.close()
