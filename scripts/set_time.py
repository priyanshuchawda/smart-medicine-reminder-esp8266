"""Set the DS3231 to the Windows computer's local date and time over USB serial."""

import argparse
from datetime import datetime
import time

import serial


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM4", help="ESP8266 serial port (default COM4)")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()

    with serial.Serial(args.port, args.baud, timeout=0.25, write_timeout=2) as port:
        time.sleep(2)  # Opening the ESP8266 serial port may reset the board.
        port.reset_input_buffer()
        local_time = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
        command = f"SET_TIME {local_time}\n"
        port.write(command.encode("ascii"))
        port.flush()
        print(f"Sent local Windows time: {local_time}")
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            response = port.readline().decode("utf-8", errors="replace").strip()
            if response:
                print(response)
                if "RTC time set" in response or "ERROR:" in response:
                    break


if __name__ == "__main__":
    main()
