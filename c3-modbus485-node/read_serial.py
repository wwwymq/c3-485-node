import sys, time
import serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM22"
seconds = int(sys.argv[2]) if len(sys.argv) > 2 else 25
s = serial.Serial(port, 115200, timeout=1)
end = time.time() + seconds
while time.time() < end:
    data = s.read(4096)
    if data:
        print(data.decode("utf-8", "ignore"), end="", flush=True)
