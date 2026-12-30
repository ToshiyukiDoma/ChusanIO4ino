"""Checks the Arduino IO4 from the PC. Close the game first.
pip install hidapi    then    python io4_check.py
"""
import time
import hid

found = hid.enumerate(0x0CA3, 0x0021)
if not found:
    raise SystemExit("FAIL: no HID device with VID 0CA3 / PID 0021")
for i in found:
    print("maker  :", i["manufacturer_string"])
    print("product:", i["product_string"])
    print("path   :", i["path"].decode(errors="replace"))
print("devices:", len(found), "(should be 1)")

dev = hid.device()
dev.open_path(found[0]["path"])

def command(cmd, arg=0):
    n = dev.write(bytes([0x10, cmd, arg]) + bytes(61))
    print(f"write command {cmd:#04x}: returned {n}", "" if n > 0 else f"FAIL {dev.error()}")

def measure(seconds=3):
    count, gap, last, report = 0, 0.0, None, None
    end = time.perf_counter() + seconds
    while time.perf_counter() < end:
        data = dev.read(64, 500)
        if not data:
            continue
        now = time.perf_counter()
        if last is not None:
            gap = max(gap, now - last)
        last, report, count = now, data, count + 1
    if not report:
        print("FAIL: no input reports")
        return
    print(f"{count / seconds:.0f} reports/s, longest gap {gap * 1000:.0f} ms, "
          f"length {len(report)}, id {report[0]}, status {report[33]:#04x}")
    print("buttons:", bytes(report[29:33]).hex())

command(0x03)          # clear status
command(0x01, 0x08)    # set comm timeout
command(0x02, 0x01)    # set sampling count
measure()              # expect status 0x30
command(0x41)          # lights off
