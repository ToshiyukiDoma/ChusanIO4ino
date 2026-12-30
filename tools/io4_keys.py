"""Forward TEST / SERVICE / COIN keys to the IO4 Arduino (Windows).
pip install pyserial    then    python io4_keys.py [COMx]
"""
import ctypes, sys, time
import serial
from serial.tools import list_ports

KEYS = [0x70, 0x71, 0x72]  # test=F1, service=F2, coin=F3 (virtual-key codes)

def find_port():
    for p in list_ports.comports():
        if p.vid == 0x0CA3 and p.pid == 0x0021:
            return p.device
    sys.exit("IO4 Arduino not found")

port = sys.argv[1] if len(sys.argv) > 1 else find_port()
get_key = ctypes.windll.user32.GetAsyncKeyState
with serial.Serial(port, 115200, write_timeout=1) as s:
    print(f"Forwarding keys to {port}. Ctrl+C to quit.")
    while True:
        bits = sum(1 << i for i, vk in enumerate(KEYS) if get_key(vk) & 0x8000)
        s.write(bytes([0x80 | bits]))
        time.sleep(0.02)
