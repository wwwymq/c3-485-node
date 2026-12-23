"""Modbus RTU slave simulator on USB-485 (COM43).
Responds to FC03 (read holding regs) and FC06 (write single reg).
Register map: reg0 = request counter (live), reg1=1234, reg2=5678, reg3=42, rest 0.
"""
import sys
import time
import serial

PORT = sys.argv[1] if len(sys.argv) > 1 else "COM43"
BAUD = int(sys.argv[2]) if len(sys.argv) > 2 else 9600
PARITY = sys.argv[3].upper() if len(sys.argv) > 3 else "N"   # N / E / O
SLAVE = 1
REGS = [0] * 64  # holding registers
REGS[1] = 1234
REGS[2] = 5678
REGS[3] = 42
# coils: recognizable pattern 0/1 alternating in groups of 4
COILS = [(i // 4) % 2 for i in range(64)]
counter = 0

def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0xA001
            else:
                crc >>= 1
    return crc

def read_frame(ser):
    """Collect one RTU frame using 3.5-char gap (10ms at 9600) as delimiter."""
    ser.timeout = 0.05
    buf = bytearray()
    t0 = time.time()
    while time.time() - t0 < 1.5:  # wait for first byte
        n = ser.read(1)
        if n:
            buf += n
            break
    else:
        ser.timeout = 1.5
        return None
    ser.timeout = 0.01  # gap delimiter: frame ends after 10ms of silence
    while True:
        n = ser.read(64)
        if not n:
            break
        buf += n
    ser.timeout = 1.5
    return bytes(buf)

def handle_frame(ser, frame):
    global counter
    addr, func = frame[0], frame[1]
    if addr != SLAVE:
        print(f"ignoring addr {addr}")
        return
    if func == 3 and len(frame) >= 8:
        start = (frame[2] << 8) | frame[3]
        qty = (frame[4] << 8) | frame[5]
        counter += 1
        REGS[0] = counter & 0xFFFF
        vals = [REGS[(start + i) % len(REGS)] for i in range(qty)]
        resp = bytearray([addr, 3, qty * 2])
        for v in vals:
            resp += bytes([(v >> 8) & 0xFF, v & 0xFF])
        c = crc16(resp)
        resp += bytes([c & 0xFF, c >> 8])
        ser.write(resp)
        print(f"[{time.strftime('%H:%M:%S')}] FC03 start={start} qty={qty} -> {len(vals)} regs")
    elif func == 1 and len(frame) >= 8:
        start = (frame[2] << 8) | frame[3]
        qty = (frame[4] << 8) | frame[5]
        vals = [COILS[(start + i) % len(COILS)] for i in range(qty)]
        nb = (qty + 7) // 8
        data = bytearray(nb)
        for i, v in enumerate(vals):
            if v:
                data[i // 8] |= 1 << (i % 8)
        resp = bytearray([addr, 1, nb]) + bytes(data)
        c = crc16(resp)
        resp += bytes([c & 0xFF, c >> 8])
        ser.write(resp)
        print(f"[{time.strftime('%H:%M:%S')}] FC01 start={start} qty={qty} -> {nb}B {bytes(data).hex()}")
    elif func == 5 and len(frame) >= 8:
        reg = (frame[2] << 8) | frame[3]
        val = (frame[4] << 8) | frame[5]
        COILS[reg % len(COILS)] = 1 if val == 0xFF00 else 0
        ser.write(frame)  # echo
        print(f"[{time.strftime('%H:%M:%S')}] FC05 coil{reg}={val == 0xFF00} (echoed)")
    elif func == 6 and len(frame) >= 8:
        reg = (frame[2] << 8) | frame[3]
        val = (frame[4] << 8) | frame[5]
        REGS[reg % len(REGS)] = val
        ser.write(frame)  # echo
        print(f"[{time.strftime('%H:%M:%S')}] FC06 reg{reg}={val} (echoed)")
    else:
        print(f"[{time.strftime('%H:%M:%S')}] unhandled func={func}: {frame.hex()}")

def respond(ser, buf):
    """Parse possibly-concatenated 8-byte RTU request frames out of the buffer."""
    while len(buf) >= 8:
        frame = bytes(buf[:8])
        crc = frame[-2] | (frame[-1] << 8)
        if crc == crc16(frame[:-2]):
            handle_frame(ser, frame)
            buf = buf[8:]
        else:
            buf = buf[1:]  # junk/glitch byte: drop and resync
    # leftover <8 bytes (glitch fragments) dropped

def open_port(port):
    par = {"N": serial.PARITY_NONE, "E": serial.PARITY_EVEN, "O": serial.PARITY_ODD}.get(PARITY, serial.PARITY_NONE)
    return serial.Serial(port, BAUD, bytesize=8, parity=par, stopbits=1, timeout=1.5)

def main():
    print(f"Modbus slave simulator on {PORT} @{BAUD}, slave addr {SLAVE}. Ctrl+C to stop.")
    ser = None
    probe_cnt = 0
    try:
        while True:
            if ser is None:
                try:
                    ser = open_port(PORT)
                    print(f"[{time.strftime('%H:%M:%S')}] {PORT} opened")
                except Exception as e:
                    print(f"[{time.strftime('%H:%M:%S')}] {PORT} not ready: {e}; retry in 3s")
                    time.sleep(3)
                    continue
            try:
                f = read_frame(ser)
                if f:
                    respond(ser, f)
                else:
                    # bus idle: probe as master every ~3s (FC03 -> slave 1)
                    probe_cnt += 1
                    if probe_cnt % 2 == 0:
                        req = bytearray([1, 3, 0, 0, 0, 8])
                        c = crc16(req)
                        req += bytes([c & 0xFF, c >> 8])
                        ser.write(bytes(req))
                        print(f"[{time.strftime('%H:%M:%S')}] PROBE FC03 -> addr1 start=0 qty=8")
            except (serial.SerialException, OSError) as e:
                print(f"[{time.strftime('%H:%M:%S')}] port error: {e}; reopening in 3s")
                try:
                    ser.close()
                except Exception:
                    pass
                ser = None
                time.sleep(3)
    except KeyboardInterrupt:
        pass
    finally:
        if ser:
            ser.close()

if __name__ == "__main__":
    main()
