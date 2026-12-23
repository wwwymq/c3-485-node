# -*- coding: utf-8 -*-
"""Zero-dependency MQTT test client (raw socket, MQTT 3.1.1, QoS0).

Usage:
  python mqtt_test_client.py pub <topic> <payload>          # publish once
  python mqtt_test_client.py sub <topic> [seconds]          # subscribe & print
  python mqtt_test_client.py roundtrip <cmd_topic> <payload> [seconds]
        # subscribe to <cmd_topic>/ack, publish to <cmd_topic>, wait for ack
"""
import socket, struct, sys, time

BROKER = ("172.16.8.103", 1883)
MQ_USER, MQ_PASS = "modbus", "Mb485Node2026"


def enc_len(n):
    out = b""
    while True:
        b = n % 128
        n //= 128
        if n:
            b |= 0x80
        out += bytes([b])
        if not n:
            return out


def connect(name="pctest"):
    s = socket.create_connection(BROKER, timeout=5)
    vh = b"\x00\x04MQTT\x04\xC2" + struct.pack(">H", 60)
    pl = struct.pack(">H", len(name)) + name.encode()
    pl += struct.pack(">H", len(MQ_USER)) + MQ_USER.encode()
    pl += struct.pack(">H", len(MQ_PASS)) + MQ_PASS.encode()
    s.sendall(b"\x10" + enc_len(len(vh) + len(pl)) + vh + pl)
    ack = s.recv(64)
    if ack[:2] != b"\x20\x02":
        raise RuntimeError("CONNACK fail: " + ack.hex())
    s.settimeout(0.3)
    return s


def publish(s, topic, payload):
    t = topic.encode()
    p = payload.encode() if isinstance(payload, str) else payload
    body = struct.pack(">H", len(t)) + t + p
    s.sendall(b"\x30" + enc_len(len(body)) + body)      # PUBLISH QoS0


def subscribe(s, topic, pkt_id=1):
    t = topic.encode()
    body = struct.pack(">H", pkt_id) + struct.pack(">H", len(t)) + t + b"\x00"
    s.sendall(b"\x82" + enc_len(len(body)) + body)


def read_packet(s, buf=b""):
    """yield (type, flags, body) for each complete packet"""
    while True:
        if len(buf) >= 2:
            rl, mult, i, ok = 0, 1, 1, False
            while i < len(buf) and i < 5:
                bb = buf[i]
                rl += (bb & 0x7F) * mult
                mult *= 128
                i += 1
                if not (bb & 0x80):
                    ok = True
                    break
            if ok and len(buf) >= i + rl:
                yield buf[0] >> 4, buf[0] & 0x0F, buf[i:i + rl]
                buf = buf[i + rl:]
                continue
        try:
            d = s.recv(512)
            if not d:
                raise ConnectionError("closed")
            buf += d
        except socket.timeout:
            yield None, 0, b""                          # idle tick


def listen(s, seconds, on_msg):
    t0 = time.time()
    for typ, flags, body in read_packet(s):
        if typ is None:
            if time.time() - t0 > seconds:
                return
            continue
        if typ == 3:                                    # PUBLISH
            tl = (body[0] << 8) | body[1]
            topic = body[2:2 + tl].decode(errors="replace")
            print("[recv] %s : %s" % (topic, body[2 + tl:].decode(errors="replace")))
            on_msg(topic, body[2 + tl:])


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    if mode == "pub":
        topic, payload = sys.argv[2], sys.argv[3]
        s = connect()
        publish(s, topic, payload)
        time.sleep(0.3)
        print("published -> %s : %s" % (topic, payload))
    elif mode == "sub":
        topic, secs = sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else 15
        s = connect("pcsub")
        subscribe(s, topic)
        print("subscribed %s, listening %.0fs..." % (topic, secs))
        listen(s, secs, lambda t, p: None)
    elif mode == "roundtrip":
        cmd_topic, payload = sys.argv[2], sys.argv[3]
        secs = float(sys.argv[4]) if len(sys.argv) > 4 else 10
        s = connect("pcrt")
        subscribe(s, cmd_topic + "/ack")
        time.sleep(0.5)
        publish(s, cmd_topic, payload)
        print("cmd sent -> %s : %s\nwaiting ack..." % (cmd_topic, payload))
        got = []

        def on_msg(t, p):
            got.append((t, p))
        listen(s, secs, on_msg)
        print("ack received:" if got else "NO ack within %.0fs" % secs)
    else:
        print(__doc__)


if __name__ == "__main__":
    main()
