"""Observe H1.2 RC on the owner's USB Serial/JTAG port. No transmit or esptool."""
import re
import sys
import time

STATUS = re.compile(
    rb"H1\.2-RC ota=VALID check=(WAIT|PASS) uptime_ms=(\d+) heap_free=(\d+) psram_free=(\d+)"
)


class Observation:
    def __init__(self):
        self.samples = 0
        self.first = self.last = None
        self.touches = 0
        self.minimum = None
        self.passed = False

    def diagnosis(self):
        if not self.samples:
            return "NO_STATUS: no complete H1.2 RC status on COM3."
        if self.touches == 0:
            return "NO_LCD_EVENTS: telemetry received, no admitted physical LCD taps."
        if self.touches < 3:
            return f"PARTIAL: {self.touches}/3 admitted LCD taps."
        if not self.passed:
            return "WAIT: taps received, firmware has not reported PASS."
        return "SHORT_WINDOW: insufficient continuous telemetry."

    def observe(self, line):
        if line == b"touch lcd admitted" and self.samples:
            self.touches += 1
        if not line.startswith(b"H1.2-RC ") and not line.startswith(b"KOKO H1 BLOCKED"):
            return False
        match = STATUS.fullmatch(line)
        if not match:
            raise ValueError("Unexpected status. Do not confirm, reset or flash.")
        check, uptime, heap, psram = match.groups()
        uptime = int(uptime)
        if self.last is not None and not 0 < uptime - self.last <= 11500:
            raise ValueError("Reset, timer rollover or telemetry gap")
        if min(int(heap), int(psram)) <= 0 or (self.passed and check != b"PASS"):
            raise ValueError("Health check failed")
        if self.first is None:
            self.first = uptime
        self.samples += 1
        self.last = uptime
        self.minimum = min(self.minimum or int(heap), int(heap))
        self.passed = check == b"PASS"
        return self.passed and self.touches >= 3 and self.samples >= 5 and uptime - self.first >= 19000


def main():
    import serial
    from serial.tools import list_ports

    ports = [p for p in list_ports.comports() if (p.vid, p.pid) == (0x303A, 0x1001)]
    if len(ports) != 1 or ports[0].device != "COM3":
        raise ValueError("Expected one USB Serial/JTAG device on COM3. Check USB and close other monitors.")
    observation = Observation()
    with serial.Serial(port=None, baudrate=115200, timeout=1) as stream:
        stream.port = ports[0].device
        stream.dtr = stream.rts = False
        stream.open()
        print("Waiting for H1.2 RC telemetry...", flush=True)
        end = time.monotonic() + 55
        buffer = b""
        while time.monotonic() < end:
            buffer += stream.read_until(b"\n", 256)
            if len(buffer) > 512:
                raise ValueError("Oversize diagnostic line")
            if not buffer.endswith(b"\n"):
                continue
            line, buffer = buffer.strip(), b""
            previous = observation.touches
            done = observation.observe(line)
            if observation.touches != previous:
                count = observation.touches
                hint = "Release and wait 3 seconds." if count < 3 else "Enough taps. Wait for PASS."
                print(f"LCD TAP {count} received. {hint}", flush=True)
            if STATUS.fullmatch(line):
                if observation.samples == 1:
                    print("TOUCH THE ROBOT SCREEN with your finger. Not the PC, head or Studio.\n3 separate short taps, 3 seconds apart. Release each time.", flush=True)
                elif observation.samples == 3 and not observation.touches:
                    print("Still zero. Tap directly on the lit face of the physical robot.", flush=True)
                check = "PASS" if observation.passed else "WAIT"
                print(f"VALID check={check} samples={observation.samples} touches={observation.touches} "
                      f"min_heap={observation.minimum}", flush=True)
            if done:
                print("PASS H1.2 RC short observation only. No reboot test.")
                return
    raise ValueError(observation.diagnosis())


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, ImportError) as error:
        sys.exit(f"STOP: {error}")
