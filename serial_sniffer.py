"""serial_sniffer.py - passive 485 bus listener on a USB-485 adapter.

Wire the adapter's A/B to the bus in parallel (third device, receive-only).
This script NEVER transmits - it just listens and logs every frame:

    python serial_sniffer.py COM43 [baud]

Output per frame: timestamp + hex + RTU decode (slave/func/regs, CRC check).
Also appends to bus_capture.log. Ctrl-C stops.

Framing strategy: requests are found by scanning for CRC-valid 8-byte frames
(glitch bytes skipped one at a time); the response is then harvested by
expected length when slave/func match. Handles fast REQ/RESP pairs that a
pure idle-gap splitter would merge, and recorder quirks like the KSB's
byte-reversed CRC in FC06 echoes.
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


def crc_ok(f):
    if len(f) < 4:
        return False
    return (f[-2] | (f[-1] << 8)) == crc16(f[:-2])


def resp_len(func, qty):
    """expected response byte count (normal responses)"""
    if func in (3, 4):
        return 5 + 2 * qty
    if func in (1, 2):
        return 5 + (qty + 7) // 8
    return 8                                 # 05/06/15/16 echo


def split_frames(buf, last):
    """returns (frames, remainder). Glitch-tolerant, split REQ and RESP.

    last = (slave, func, exp) of the most recent request, or None.
    If the buffer head looks like a partial response of `last`, WAIT for more
    bytes instead of skipping them as noise."""
    frames = []
    i = 0
    while True:
        # buffer head continues the pending request's response
        # last = (req_frame, slave, func, exp)
        if last and i == 0 and len(buf) >= 2 and buf[0] == last[1] and (buf[1] & 0x7F) == last[2]:
            req, slave, func, exp = last
            if buf[1] & 0x80:                # exception response
                if len(buf) >= 5:
                    frames.append(buf[:5]); i = 5; last = None
                else:
                    return frames, buf       # partial, wait
            elif func in (5, 6, 15, 16):
                # echo may carry byte-reversed CRC (KSB quirk): match content
                if len(buf) >= 8 and buf[:6] == req[:6]:
                    frames.append(buf[:8]); i = 8; last = None
                elif len(buf) < 8:
                    return frames, buf
            elif len(buf) >= exp and crc_ok(buf[:exp]):
                frames.append(buf[:exp]); i = exp; last = None
            elif len(buf) < exp and not (len(buf) >= 8 and crc_ok(buf[:8])):
                return frames, buf           # partial response, wait
        if len(buf) - i < 8:
            break
        seg = buf[i:]
        if not crc_ok(seg[:8]):
            # a partial response may also start mid-buffer after noise
            if (last and len(buf) - i >= 2 and buf[i] == last[1]
                    and (buf[i + 1] & 0x7F) == last[2] and len(buf) - i < last[3]):
                break                     # wait for the rest of it
            i += 1                        # skip glitch byte, retry
            continue
        slave, func = seg[0], seg[1] & 0x7F
        if func not in FUNC_NAMES:
            i += 1
            continue
        qty = (seg[4] << 8) | seg[5]
        if func in (5, 6):
            qty = 1                       # single write: val in 4..5
        frames.append(seg[:8])            # the request
        i += 8
        seg = buf[i:]
        if not seg:
            break
        # exception response: [slave, func|0x80, exc, crc, crc]
        if len(seg) >= 5 and seg[0] == slave and seg[1] == (func | 0x80):
            frames.append(seg[:5])
            i += 5
            continue
        # normal response: same slave, same func, expected length
        exp = resp_len(func, qty)
        if seg[0] == slave and seg[1] == func:
            if len(seg) < exp:
                return frames, buf[i:]    # wait for the rest
            frames.append(seg[:exp])
            i += exp
            continue
        # no matching response - remainder re-scanned next round
        break
    return frames, buf[i:]


def decode(f):
    if len(f) < 4:
        return "SHORT (%d bytes)" % len(f)
    crc_bad = not crc_ok(f)
    slave, func = f[0], f[1]
    if func & 0x80:
        s = "slave %d EXCEPTION %d (req FC%02d)" % (slave, f[2] if len(f) > 2 else -1, func & 0x7F)
        return s + ("  ** CRC BAD **" if crc_bad else "")
    name = FUNC_NAMES.get(func, "FC%02d" % func)
    if func in (1, 2, 3, 4):
        if len(f) == 8:
            addr = (f[2] << 8) | f[3]
            return "slave %d FC%02d %s REQ addr=%d qty=%d" % (slave, func, name, addr, (f[4] << 8) | f[5])
        n = f[2]
        vals = f[3:-2]
        if func in (3, 4):
            regs = [int.from_bytes(vals[j:j+2], "big") for j in range(0, n - n % 2, 2)]
            s = "slave %d FC%02d %s RESP regs=%s" % (slave, func, name, regs)
        else:
            bits = [b for v in vals for b in [(v >> k) & 1 for k in range(8)]][:n]
            s = "slave %d FC%02d %s RESP bits=%s" % (slave, func, name, bits)
        return s + ("  ** CRC BAD **" if crc_bad else "")
    if func in (5, 6):
        addr = (f[2] << 8) | f[3]
        val = (f[4] << 8) | f[5]
        s = "slave %d FC%02d %s addr=%d val=%d (echo)" % (slave, func, name, addr, val)
        return s + ("  ** CRC BAD **" if crc_bad else "")
    if func in (15, 16):
        s = "slave %d FC%02d %s addr=%d qty=%d (echo)" % (
            slave, func, name, (f[2] << 8) | f[3], (f[4] << 8) | f[5])
        return s + ("  ** CRC BAD **" if crc_bad else "")
    return "slave %d %s len=%d" % (slave, name, len(f))


def emit(f, log):
    ts = time.strftime("%H:%M:%S") + ".%03d" % (time.time() % 1 * 1000)
    hexs = " ".join("%02x" % b for b in f)
    line = "%s  %s\n      %s" % (ts, hexs, decode(f))
    print(line)
    log.write(line + "\n")
    log.flush()


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM43"
    baud = int(sys.argv[2]) if len(sys.argv) > 2 else 9600
    s = serial.Serial(port, baud, timeout=0.006)   # ~3.5 chars @9600 = 3.6ms
    log = open(LOG_FILE, "a", encoding="utf-8")
    print("sniffing %s @ %d (receive-only, log: %s) - Ctrl-C to stop" % (port, baud, LOG_FILE))
    buf = b""
    last = None                              # (req_frame, slave, func, exp)
    last_byte_seen = time.time()
    n = 0
    try:
        while True:
            chunk = s.read(512)
            now = time.time()
            if chunk:
                buf += chunk
                last_byte_seen = now
                fs, buf = split_frames(buf, last)
                for f in fs:
                    emit(f, log)
                    n += 1
                    if len(f) == 8 and crc_ok(f) and (f[1] & 0x7F) in FUNC_NAMES:
                        slave, func = f[0], f[1] & 0x7F
                        qty = (f[4] << 8) | f[5]
                        if func in (5, 6):
                            qty = 1
                        last = (f, slave, func, resp_len(func, qty))
            elif buf and now - last_byte_seen > 0.006:   # idle gap -> flush
                emit(buf, log)
                n += 1
                buf = b""
                last = None
    except KeyboardInterrupt:
        print("\nstopped, %d frames logged" % n)


if __name__ == "__main__":
    main()
