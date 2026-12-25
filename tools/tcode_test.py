#!/usr/bin/env python3
"""Sweep TCode L0 so you can check BusDriver before flashing the board.

LSR1 emits only L0. BusDriver's L1/L2/R axes stay at their default
neutral value (0.5), so there is no rotation.

UDP (BusDriver: Values source = Udp, port 8889):
    python tcode_test.py --host 127.0.0.1 --port 8889

Serial (BusDriver: Values source = Serial):
    python tcode_test.py --serial COM5 --baud 115200

Ctrl+C sends neutral (L05000).
"""

from __future__ import annotations

import argparse
import socket
import time


def frame(value: int) -> str:
    return f"L0{value:04d}\n"


class UdpSender:
    def __init__(self, host: str, port: int) -> None:
        self.addr = (host, port)
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    def send(self, text: str) -> None:
        self.sock.sendto(text.encode("ascii"), self.addr)

    def close(self) -> None:
        self.sock.close()


class SerialSender:
    def __init__(self, port: str, baud: int) -> None:
        try:
            import serial  # type: ignore
        except ImportError as exc:
            raise SystemExit(
                "pyserial is required for --serial: python -m pip install pyserial"
            ) from exc

        self.serial = serial.Serial(port, baudrate=baud, timeout=1, write_timeout=1)

    def send(self, text: str) -> None:
        self.serial.write(text.encode("ascii"))
        self.serial.flush()

    def close(self) -> None:
        self.serial.close()


def sweep(sender) -> None:
    for value in list(range(5000, 9001, 250)) + list(range(9000, 4999, -250)):
        sender.send(frame(value))
        print(f"TX L0={value}", flush=True)
        time.sleep(0.05)
    sender.send(frame(5000))
    time.sleep(0.35)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1", help="PC running VaM (UDP mode)")
    parser.add_argument("--port", type=int, default=8889, help="BusDriver UDP port")
    parser.add_argument("--serial", metavar="COM_PORT", help="use a serial port instead of UDP")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--once", action="store_true", help="send neutral once and exit")
    args = parser.parse_args()

    if args.serial:
        sender = SerialSender(args.serial, args.baud)
        transport = f"serial {args.serial} @ {args.baud}"
    else:
        sender = UdpSender(args.host, args.port)
        transport = f"UDP {args.host}:{args.port}"

    print(f"TCode L0 test via {transport}")
    sender.send(frame(5000))

    if args.once:
        sender.close()
        return

    try:
        while True:
            sweep(sender)
    except KeyboardInterrupt:
        sender.send(frame(5000))
        print("\nneutral sent; stopped", flush=True)
    finally:
        sender.close()


if __name__ == "__main__":
    main()
