"""serial_tcp_bridge.py - bridge/monitor for the ESP32 485 node passthrough (TCP:502).

Two modes:

  proxy <local_port> <node_ip> [node_port]
      TCP-to-TCP sniffing proxy, NO driver needed.
      Any Modbus software that supports TCP connects to localhost:<local_port>;
      traffic is forwarded to the node and every direction is logged.

  com <COMx> <node_ip> [node_port]
      Virtual-COM mode. Requires the com0com null-modem driver:
        1) install com0com  ->  it creates a paired pair, default COM3 <-> COM4
        2) point your Modbus software at COM3
        3) run:  python serial_tcp_bridge.py com COM4 172.16.9.160 502
      Everything the software sends on COM3 is forwarded to the node over TCP
      and replies are written back to COM3; all frames are logged.

Logging: hex bytes per direction with timestamps, RTU frames (valid CRC) are
decoded as slave/func/regs. Console + modbus_capture.log in the current dir.

Examples:
  python serial_tcp_bridge.py proxy 5021 172.16.9.160
  python serial_tcp_bridge.py com COM4 172.16.9.160 502
"""
import socket
import sys
import threading
import time

import serial  # pyserial

LOG_FILE = "modbus_capture.log"
LOG_LOCK = threading.Lock()
_log_fh = open(LOG_FILE, "a", encoding="utf-8")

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


def log(tag, data):
    """tag: 'TX->node' or 'RX<-node'; data: bytes chunk"""
    ts = time.strftime("%H:%M:%S") + ".%03d" % (time.time() % 1 * 1000)
    hexs = " ".join("%02x" % b for b in data)
    note = ""
    if len(data) >= 4:
        c = data[-2] | (data[-1] << 8)
        if c == crc16(data[:-2]) and (data[1] in FUNC_NAMES or data[1] & 0x80):
            f = data[1]
            if f & 0x80:
                note = "EXC code %d" % (data[2] if len(data) > 2 else -1)
            else:
                note = "slave %d, FC%02d %s" % (data[0], f, FUNC_NAMES.get(f, ""))
                if f in (3, 4) and len(data) >= 7 and tag.startswith("RX"):
                    note += ", %d regs" % (data[2] // 2)
    line = "%s  %-9s  %-40s  %s" % (ts, tag, hexs, note)
    with LOG_LOCK:
        print(line)
        _log_fh.write(line + "\n")
        _log_fh.flush()


def _read(o):
    """read a chunk from serial or socket; raises on socket close"""
    if isinstance(o, serial.Serial):
        return o.read(256)          # empty on timeout = keep going
    d = o.recv(256)
    if not d:
        raise ConnectionError("peer closed")
    return d


def _write(o, chunk):
    if isinstance(o, serial.Serial):
        o.write(chunk)
    else:
        o.sendall(chunk)


def pipe(src, dst, tag):
    """forward bytes src -> dst, logging each chunk (works for any mix)"""
    try:
        while True:
            chunk = _read(src)
            log(tag, chunk)
            _write(dst, chunk)
    except (OSError, serial.SerialException, ConnectionError) as e:
        print("pipe closed:", tag, e)


def run_pair(a, b, tag_ab, tag_ba):
    t1 = threading.Thread(target=pipe, args=(a, b, tag_ab), daemon=True)
    t2 = threading.Thread(target=pipe, args=(b, a, tag_ba), daemon=True)
    t1.start()
    t2.start()
    t1.join()
    t2.join()


def mode_proxy(local_port, node_ip, node_port):
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", local_port))
    srv.listen(1)
    print("proxy: listening 127.0.0.1:%d -> %s:%d  (log: %s)"
          % (local_port, node_ip, node_port, LOG_FILE))
    while True:
        cli, addr = srv.accept()
        print("proxy: client", addr)
        try:
            up = socket.create_connection((node_ip, node_port), timeout=5)
        except OSError as e:
            print("proxy: node connect failed:", e)
            cli.close()
            continue
        run_pair(cli, up, "TX->node", "RX<-node")


def mode_com(comport, node_ip, node_port):
    s = serial.Serial(comport, timeout=0.05)   # baud irrelevant for com0com pair
    print("com: opened %s -> %s:%d  (log: %s)"
          % (comport, node_ip, node_port, LOG_FILE))
    while True:
        try:
            up = socket.create_connection((node_ip, node_port), timeout=5)
        except OSError as e:
            print("com: node connect failed, retry in 2s:", e)
            time.sleep(2)
            continue
        print("com: node connected")
        run_pair(s, up, "TX->node", "RX<-node")


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("proxy", "com"):
        print(__doc__)
        sys.exit(1)
    mode = sys.argv[1]
    if mode == "proxy":
        lp = int(sys.argv[2])
        nip = sys.argv[3]
        np_ = int(sys.argv[4]) if len(sys.argv) > 4 else 502
        mode_proxy(lp, nip, np_)
    else:
        comport = sys.argv[2]
        nip = sys.argv[3]
        np_ = int(sys.argv[4]) if len(sys.argv) > 4 else 502
        mode_com(comport, nip, np_)


if __name__ == "__main__":
    main()
