"""serial_sniffer.py - passive 485 bus listener on a USB-485 adapter.

Wire the adapter's A/B to the bus in parallel (third device, receive-only).
This script NEVER transmits - it just listens and logs every frame:

    python serial_sniffer.py COM43 [baud]

Output per frame: timestamp + hex + RTU decode (slave/func/regs, CRC check,
request-vs-response guess). Also appends to bus_capture.log. Ctrl-C stops.
"""
import serial
import sys
import time

LOG_FILE = "bus_capture.log"

FUNC_NAMES = {
    1: "read coils", 2: "read din", 3: "read hold", 4: "read input",
    5: "write coil", 6: "write reg", 15: "write coils", 16: "write regs",
}


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def decode(f, last_req):
    """human summary + request/response guess"""
    if len(f) < 4:
        return "SHORT (%d bytes)" % len(f)
    c = f[-2] | (f[-1] << 8)
    crc_ok = c == crc16(f[:-2])
    slave, func = f[0], f[1]
    if not crc_ok:
        return "slave %d FC%02d  ** CRC BAD **" % (slave, func)
    if func & 0x80:
        return "slave %d EXCEPTION %d (req FC%02d)" % (slave, func & 0x7F, f[2])
    name = FUNC_NAMES.get(func, "FC%02d" % func)
    if func in (1, 2, 3, 4) and len(f) == 8:
        addr = (f[2] << 8) | f[3]
        qty = (f[4] << 8) | f[5]
        return "slave %d FC%02d %s REQ addr=%d qty=%d" % (slave, func, name, addr, qty)
    if func in (1, 2, 3, 4):
        n = f[2]
        vals = f[3:-2]
        if func in (3, 4):
            regs = [int.from_bytes(vals[i:i+2], "big") for i in range(0, n - n % 2, 2)]
            return "slave %d FC%02d %s RESP regs=%s" % (slave, func, name, regs)
        return "slave %d FC%02d %s RESP bits=%s" % (slave, func, name, [b for v in vals for b in [(v >> i) & 1 for i in range(8)]][: n])
    if func in (5, 6):
        addr = (f[2] << 8) | f[3]
        val = (f[4] << 8) | f[5]
        return "slave %d FC%02d %s addr=%d val=%d (echo)" % (slave, func, name, addr, val)
    if func in (15, 16):
        addr = (f[2] << 8) | f[3]
        qty = (f[4] << 8) | f[5]
        return "slave %d FC%02d %s addr=%d qty=%d (echo)" % (slave, func, name, addr, qty)
    return "slave %d %s len=%d" % (slave, name, len(f))


def crc_ok(f):
    if len(f) < 4:
        return False
    return (f[-2] | (f[-1] << 8)) == crc16(f[:-2])


RESP_LEN = {1: None, 2: None, 3: None, 4: None, 5: 8, 6: 8, 15: 8, 16: 8}


def split_frames(buf):
    """greedy RTU splitter: request (CRC-valid, 8B) + expected response length.
    returns (frames, remainder)"""
    frames = []
    i = 0
    while True:
        seg = buf[i:]
        if len(seg) < 8 or not crc_ok(seg[:8]):
            break
        func = seg[1] & 0x7F
        if func in (1, 2, 3, 4):
            qty = (seg[4] << 8) | seg[5]
            # resp: slave+func+count+payload+crc
            exp = (5 + 2 * qty) if func in (3, 4) else (5 + (qty + 7) // 8)
            # exception response (5 bytes)
            if len(seg) >= 13 and seg[8] == (seg[1] | 0x80) and crc_ok(seg[8:13]):
                frames.append(seg[:13]); i += 13; continue
            if len(seg) < 8 + exp:
                break
            frames.append(seg[:8 + exp]); i += 8 + exp; continue
        if func in (5, 6, 15, 16):
            frames.append(seg[:8]); i += 8; continue
        break
    return frames, buf[i:]


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM43"
    baud = int(sys.argv[2]) if len(sys.argv) > 2 else 9600
    s = serial.Serial(port, baud, timeout=0.006)   # ~3.5 chars @9600 = 3.6ms
    log = open(LOG_FILE, "a", encoding="utf-8")
    print("sniffing %s @ %d (receive-only, log: %s) - Ctrl-C to stop" % (port, baud, LOG_FILE))
    buf = b""
    last = time.time()
    n = 0
    try:
        while True:
            chunk = s.read(512)
            now = time.time()
            if chunk:
                buf += chunk
                last = now
                fs, buf = split_frames(buf)
                for f in fs:
                    emit(f, log)
                    n += 1
            elif buf and now - last > 0.006:    # idle gap -> flush remainder
                emit(buf, log)
                n += 1
                buf = b""
    except KeyboardInterrupt:
        print("\nstopped, %d frames logged" % n)


def emit(f, log):
    ts = time.strftime("%H:%M:%S") + ".%03d" % (time.time() % 1 * 1000)
    hexs = " ".join("%02x" % b for b in f)
    print("%s  %s" % (ts, hexs))
    print("      %s" % decode(f, None))
    log.write("%s  %s\n      %s\n" % (ts, hexs, decode(f, None)))
    log.flush()


if __name__ == "__main__":
    main()
