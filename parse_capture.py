"""parse_capture.py - fetch raw 485 capture from the node and decode offline.

The node firmware (sniff.py extra coroutine) stores ONLY raw bytes, grouped
into segments by >=30ms idle gaps (ring buffer, oldest dropped). This script
pulls GET http://<host>/api/cap and decodes with the same framing algorithm
as serial_sniffer.py (CRC-scan + FC-based response length + FC06 quirk).

Usage:
    python parse_capture.py                     # fetch once, decode, print
    python parse_capture.py --watch 2           # poll every 2s, live decode
    python parse_capture.py --file dump.json    # decode a local /api/cap dump
Options:
    --host 172.16.9.160     node IP
    --out bus_capture.log   append decoded lines here
Decoded line: [up <seg-t>s] <hex>  ->  <RTU decode>
"""
import argparse
import json
import sys
import time
import urllib.request

from serial_sniffer import crc_ok, resp_len, split_frames, decode, FUNC_NAMES

opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))  # no proxy


def fetch_cap(host):
    with opener.open("http://%s/api/cap" % host, timeout=10) as r:
        return json.loads(r.read().decode())


class Stream:
    """persistent decoder: request->response pairing survives across segments"""

    def __init__(self, out=None):
        self.buf = b""
        self.last = None          # (req_frame, slave, func, exp)
        self.n = 0
        self.out = open(out, "a", encoding="utf-8") if out else None

    def feed(self, data, ts):
        self.buf += data
        frames, self.buf = split_frames(self.buf, self.last)
        for f in frames:
            self.emit(f, ts)
            if len(f) == 8 and crc_ok(f) and (f[1] & 0x7F) in FUNC_NAMES:
                slave, func = f[0], f[1] & 0x7F
                qty = (f[4] << 8) | f[5]
                if func in (5, 6):
                    qty = 1
                self.last = (f, slave, func, resp_len(func, qty))
        if self.buf:              # idle gap reached on device -> leftover is noise
            self.emit(self.buf, ts)
            self.buf = b""
            self.last = None

    def emit(self, f, ts):
        hexs = " ".join("%02x" % b for b in f)
        line = "[up %ss] %s\n    -> %s" % (ts, hexs, decode(f))
        print(line)
        if self.out:
            self.out.write(line + "\n")
        self.n += 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="172.16.9.160")
    ap.add_argument("--file", help="local JSON dump instead of fetching")
    ap.add_argument("--watch", type=float, default=0, help="poll interval seconds (0=once)")
    ap.add_argument("--out", default="bus_capture.log")
    args = ap.parse_args()

    st = Stream(out=args.out)
    last_n = -1
    if args.file:
        with open(args.file, encoding="utf-8") as fh:
            cap = json.load(fh).get("cap", [])
        for seg in cap:
            st.feed(bytes.fromhex(seg["hex"]), seg["t"])
        print("-- %d frames decoded from %s" % (st.n, args.file))
        return

    print("fetching http://%s/api/cap%s" % (args.host, " every %ss" % args.watch if args.watch else ""))
    try:
        while True:
            try:
                cap = fetch_cap(args.host).get("cap", [])
                new = [s for s in cap if s["n"] > last_n]
                if new and last_n >= 0 and new[0]["n"] > last_n + 1:
                    print("-- ring dropped %d old segment(s)" % (new[0]["n"] - last_n - 1))
                for seg in new:
                    st.feed(bytes.fromhex(seg["hex"]), seg["t"])
                    last_n = seg["n"]
            except Exception as e:
                print("-- fetch/parse error: %s" % e)
            if not args.watch:
                break
            time.sleep(args.watch)
    except KeyboardInterrupt:
        print("\nstopped, %d frames decoded" % st.n)


if __name__ == "__main__":
    main()
