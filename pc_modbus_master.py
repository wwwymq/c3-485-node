"""PC-side Modbus RTU master over ESP32 passthrough (TCP 502).
Usage:
  python pc_modbus_master.py                # interactive
  python pc_modbus_master.py read 3 0 8    # FC03 read 8 holding regs from 0
  python pc_modbus_master.py coils 1 0 16  # FC01 read 16 coils from 0
  python pc_modbus_master.py wreg 6 100 42 # FC06 write single reg
  python pc_modbus_master.py wcoil 5 3 1   # FC05 write coil=1
"""
import sys
import socket
import struct

HOST, PORT = "172.16.9.160", 502
SLAVE = 1


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def frame(func, *args):
    if func in (1, 2, 3, 4):
        body = bytes([SLAVE, func]) + struct.pack(">HH", args[0], args[1])
    elif func in (5, 6):
        body = bytes([SLAVE, func]) + struct.pack(">HH", args[0], args[1])
    else:
        raise ValueError("unsupported func")
    return body + struct.pack("<H", crc16(body))


def parse(resp, func, qty):
    if len(resp) < 5:
        return None, "short reply (%d B): %s" % (len(resp), resp.hex())
    if resp[1] & 0x80:
        return None, "modbus exception code %d" % resp[2]
    if func in (3, 4):
        vals = [(resp[3 + i * 2] << 8) | resp[4 + i * 2] for i in range(resp[2] // 2)]
        return vals, None
    if func in (1, 2):
        return [bool((resp[3 + i // 8] >> (i % 8)) & 1) for i in range(qty)], None
    if func in (5, 6):
        return "echo " + resp.hex(), None
    return None, "?"


class Client:
    def __init__(self):
        self.s = socket.create_connection((HOST, PORT), timeout=5)
        self.s.settimeout(3)

    def request(self, func, *args):
        req = frame(func, *args)
        self.s.send(req)
        qty = args[1] if func in (1, 2, 3, 4) else 1
        want = (5 + 2 * qty if func in (3, 4)
                else 5 + (qty + 7) // 8 if func in (1, 2) else 8)
        resp = b""
        t0 = __import__("time").time()
        while __import__("time").time() - t0 < 2.5 and len(resp) < want:
            try:
                c = self.s.recv(256)
                if c:
                    resp += c
            except socket.timeout:
                break
        return parse(resp, func, qty) + (req,)

    def close(self):
        self.s.close()


HELP = """commands:
  read  <start> <qty>        FC03 read holding registers
  iread <start> <qty>        FC04 read input registers
  coils <start> <qty>        FC01 read coils
  din   <start> <qty>        FC02 read discrete inputs
  wreg  <reg> <value>        FC06 write single register
  wcoil <coil> <0|1>         FC05 write single coil
  quit"""


def main():
    cli = Client()
    print("connected to %s:%d (passthrough, node polling paused)" % (HOST, PORT))
    print(HELP)
    while True:
        try:
            line = input("modbus> ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if not line:
            continue
        parts = line.split()
        cmd = parts[0].lower()
        if cmd in ("quit", "exit", "q"):
            break
        try:
            if cmd == "read" and len(parts) == 3:
                vals, err, _ = cli.request(3, int(parts[1]), int(parts[2]))
            elif cmd == "iread" and len(parts) == 3:
                vals, err, _ = cli.request(4, int(parts[1]), int(parts[2]))
            elif cmd == "coils" and len(parts) == 3:
                vals, err, _ = cli.request(1, int(parts[1]), int(parts[2]))
            elif cmd == "din" and len(parts) == 3:
                vals, err, _ = cli.request(2, int(parts[1]), int(parts[2]))
            elif cmd == "wreg" and len(parts) == 3:
                vals, err, _ = cli.request(6, int(parts[1]), int(parts[2]))
            elif cmd == "wcoil" and len(parts) == 3:
                v = 0xFF00 if int(parts[2]) else 0x0000
                vals, err, _ = cli.request(5, int(parts[1]), v)
            else:
                print(HELP)
                continue
            if err:
                print("ERR:", err)
            else:
                print(vals if not isinstance(vals, list)
                      else ("coils: " + "".join("1" if b else "0" for b in vals)
                            if cmd in ("coils", "din")
                            else "regs(%d): %s" % (len(vals), vals)))
        except (ValueError, IndexError):
            print("bad args;", HELP)
        except (socket.timeout, OSError) as e:
            print("network:", e)
    cli.close()
    print("bye")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        m = {"read": 3, "iread": 4, "coils": 1, "din": 2, "wreg": 6, "wcoil": 5}
        cmd = sys.argv[1].lower()
        if cmd not in m:
            print(HELP)
            sys.exit(1)
        args = [int(a) for a in sys.argv[2:]]
        if cmd == "wcoil" and args and args[1] in (0, 1):
            args[1] = 0xFF00 if args[1] else 0
        cli = Client()
        vals, err, _ = cli.request(m[cmd], *args)
        cli.close()
        if err:
            print("ERR:", err)
        else:
            print(vals)
    else:
        main()
