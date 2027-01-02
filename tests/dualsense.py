"""A DualSense on a cable, made up by the Linux kernel's uhid: its reports go through the system's driver and SDL to the bytes a game's pad driver reads.

    python tests/dualsense.py <ps2padtest>

Steering, both triggers (not pressed, half, whole) and every button. Needs write access to /dev/uhid and read access to the hidraw devices it makes; CI gives both.
The controller answers what a driver asks at the start (calibration, address, firmware) with plain values. Its lights, sound and rumble are not looked at."""
import os
import re
import select
import struct
import subprocess
import sys
import threading
import time

program = os.path.abspath(sys.argv[1])
failed = 0


def check(ok, what, more=""):
    global failed
    failed += not ok
    print("ok  " if ok else "FAIL", what, "" if ok else more, flush=True)


DESTROY, GET_REPORT, GET_REPORT_REPLY, CREATE2, INPUT2, SET_REPORT, SET_REPORT_REPLY = 1, 9, 10, 11, 12, 13, 14  # linux/uhid.h
# what it says about itself: a game pad; report 1 in (63 bytes), 2 out (47), and the three features that are asked for
DESCRIPTOR = bytes.fromhex("0501 0905 a101 0600ff" "8501 0920 1500 26ff00 7508 953f 8102" "8502 0921 952f 9102" "8505 0922 9528 b102" "8509 0923 9513 b102" "8520 0924 953f b102" "c0")


def feature(number):
    if number == 5:  # the sensors: any sensible numbers, no zeros where the driver divides
        return (b"\5" + struct.pack("<17h", 0, 0, 0, *[8192, -8192] * 3, 540, 540, *[8192, -8192] * 3)).ljust(41, b"\0")
    if number == 9:  # the address of this controller
        return (b"\x09" + bytes.fromhex("010203040506")).ljust(20, b"\0")
    return b"\x20".ljust(64, b"\0") if number == 0x20 else b""


class Controller:
    # 0x111: version 1.11 of the HID standard, as the real one says on a cable. The system's driver adds 0x8000, and by that number SDL knows its layout.
    def __init__(self):
        self.state, self.count, self.on, self.asked = {}, 0, True, set()
        self.device = os.open("/dev/uhid", os.O_RDWR)
        self.send(struct.pack("<I128s64s64sHHIIII", CREATE2, b"Sony Interactive Entertainment DualSense Wireless Controller", b"", b"", len(DESCRIPTOR), 3, 0x054C, 0x0CE6, 0x111, 0) + DESCRIPTOR)
        self.thread = threading.Thread(target=self.run, daemon=True)
        self.thread.start()

    def send(self, event):
        os.write(self.device, event)

    def report(self):
        s, r = self.state, bytearray(64)
        r[0], r[1:7] = 1, bytes((s.get("lx", 128), s.get("ly", 128), s.get("rx", 128), s.get("ry", 128), s.get("l2", 0), s.get("r2", 0)))
        r[7] = self.count = self.count + 1 & 255
        r[8] = s.get("hat", 8) | s.get("face", 0)
        r[9], r[10] = s.get("more", 0) | (4 if s.get("l2") else 0) | (8 if s.get("r2") else 0), s.get("middle", 0)
        r[33] = r[37] = 0x80  # no finger on the touch pad
        return bytes(r)

    def run(self):  # a report every 4 ms, as on a cable, and answers in between
        while self.on:
            while select.select([self.device], [], [], 0.004)[0]:
                event = os.read(self.device, 4380)
                kind, number = struct.unpack_from("<II", event)
                if kind == GET_REPORT:
                    answer = feature(event[8])
                    self.asked.add(event[8])
                    self.send(struct.pack("<IIHH", GET_REPORT_REPLY, number, 0 if answer else 5, len(answer)) + answer)  # 5: EIO
                elif kind == SET_REPORT:
                    self.send(struct.pack("<IIH", SET_REPORT_REPLY, number, 0))
            report = self.report()
            self.send(struct.pack("<IH", INPUT2, len(report)) + report)

    def close(self):
        self.on = False
        self.thread.join(5)
        self.send(struct.pack("<I", DESTROY))
        os.close(self.device)


def main():
    if not os.access("/dev/uhid", os.W_OK):
        print("SKIP: no access to /dev/uhid")
        return 77
    controller = Controller()
    time.sleep(1.5)  # the system's driver, and the rights of the new devices
    env = {k: v for k, v in os.environ.items() if not k.startswith(("PS2_", "SDL_"))}
    env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    game = subprocess.Popen([program, "watch"], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    lines = []
    threading.Thread(target=lambda: lines.extend(iter(game.stdout.readline, "")), daemon=True).start()

    def last():  # buttons, the four sticks (right x, right y, left x, left y), twelve pressures
        found = [line for line in list(lines) if line.startswith("reads ")]
        if not found:
            return None
        numbers = [int(x, 16) for x in found[-1].split()[1:]]
        return numbers[0], numbers[1:5], numbers[5:]

    def wait(good, what):
        if failed > 4:
            return  # enough to see what is wrong
        end = time.monotonic() + 5
        while not ((seen := last()) and good(*seen)) and time.monotonic() < end and game.poll() is None:
            time.sleep(0.01)
        check(seen is not None and good(*seen), what, str(seen) if seen else "".join(lines)[-1500:])

    try:
        end = time.monotonic() + 30
        while not any(line.startswith("controller ") for line in list(lines)) and time.monotonic() < end and game.poll() is None:
            time.sleep(0.05)
        said = next((line.strip() for line in lines if line.startswith("controller ")), "")
        check(said.startswith("controller DualSense "), "it is found, as a DualSense", said or "".join(lines)[-1500:])
        print(f"note: {said}; asked for features {sorted(controller.asked)}")
        if not said:
            return 1
        middle = lambda sticks: all(120 <= v <= 136 for v in sticks)
        rest = lambda buttons, sticks, pressure: not buttons and middle(sticks) and not any(pressure)
        wait(rest, "nothing is pressed")
        for name, value, low, high in (("left", 0, 0, 2), ("half left", 64, 0x28, 0x60), ("half right", 192, 0xA0, 0xD8), ("right", 255, 0xFD, 0xFF)):
            controller.state = {"lx": value}
            wait(lambda b, s, p: not b and low <= s[2] <= high and middle(s[:2] + s[3:]), f"steering {name}")
        for name, key, bit, at in (("L2", "l2", 8, 10), ("R2", "r2", 9, 11)):
            controller.state = {key: 128}
            wait(lambda b, s, p: 100 <= p[at] <= 156 and not any(p[:at] + p[at + 1:]), f"{name} half")
            controller.state = {key: 255}
            wait(lambda b, s, p: b == 1 << bit and p[at] == 255 and not any(p[:at] + p[at + 1:]), f"{name} whole")
            controller.state = {}
            wait(rest, f"{name} released")
        for name, state, bit in (("Cross", {"face": 0x20}, 14), ("Circle", {"face": 0x40}, 13), ("Square", {"face": 0x10}, 15), ("Triangle", {"face": 0x80}, 12), ("L1", {"more": 1}, 10), ("R1", {"more": 2}, 11),
                                 ("Create", {"more": 0x10}, 0), ("Options", {"more": 0x20}, 3), ("L3", {"more": 0x40}, 1), ("R3", {"more": 0x80}, 2), ("up", {"hat": 0}, 4), ("right", {"hat": 2}, 5),
                                 ("down", {"hat": 4}, 6), ("left", {"hat": 6}, 7)):
            controller.state = state
            wait(lambda b, s, p: b == 1 << bit and middle(s), name)
            controller.state = {}
            wait(rest, f"{name} released")
        controller.state = {"lx": 255, "r2": 200, "face": 0x10}
        wait(lambda b, s, p: b & 1 << 15 and s[2] >= 0xFD and 170 <= p[11] <= 230, "steering, accelerator and Square together")
    finally:
        controller.close()
        game.kill()
        game.wait(10)
    print(f"DualSense on a cable: {failed} failed")
    return 1 if failed else 0


sys.exit(main())
