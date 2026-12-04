import argparse
import math
import os
import socket
import time
from contextlib import ExitStack

from pymavlink import mavutil


class Writer:
    def __init__(self, send):
        self.send = send

    def write(self, data):
        self.send(data)
        return len(data)


def transmit(mavlink):
    start = time.monotonic()
    print("Sending telemetry for 10 seconds", flush=True)
    while (elapsed := time.monotonic() - start) < 10:
        if elapsed < 5:
            pitch = 0.25 * math.sin(elapsed)
            mavlink.attitude_send(int(elapsed * 1000), -pitch, pitch, 0, 0, 0, 0)
        mavlink.vfr_hud_send(20 + elapsed, 20 + elapsed, 90, 50, 150 + elapsed, 2)
        terrain_altitude = 50 + elapsed if elapsed < 8 else -1001
        mavlink.altitude_send(int(elapsed * 1_000_000), 150 + elapsed, 150 + elapsed,
                          50 + elapsed, 50 + elapsed, terrain_altitude, -1)
        time.sleep(0.05)
    print("Transmission finished.", flush=True)


def main():
    parser = argparse.ArgumentParser(description="Local MAVLink test transmitter for UDP, TCP, or a Linux pseudo-terminal.")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--tcp", action="store_true")
    mode.add_argument("--serial", action="store_true")
    parser.add_argument("port", nargs="?", type=int)
    arguments = parser.parse_args()
    if arguments.serial and arguments.port is not None:
        parser.error("Serial mode creates its own pseudo-terminal.")
    if arguments.port is not None and not 1 <= arguments.port <= 65535:
        parser.error("Port must be between 1 and 65535.")

    with ExitStack() as cleanup:
        if arguments.serial:
            import pty
            import tty
            master, slave = pty.openpty()
            cleanup.callback(os.close, master)
            cleanup.callback(os.close, slave)
            tty.setraw(slave)
            print("Open this port in UAVHUD:", os.ttyname(slave), flush=True)
            input("Press Enter once UAVHUD has opened the port: ")

            def send(data):
                remaining = memoryview(data)
                while remaining:
                    remaining = remaining[os.write(master, remaining):]
            mavlink = mavutil.mavlink.MAVLink(Writer(send), srcSystem=1, srcComponent=1)
        elif arguments.tcp:
            port = arguments.port or 5760
            server = cleanup.enter_context(socket.socket(socket.AF_INET, socket.SOCK_STREAM))
            server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            server.bind(("127.0.0.1", port))
            server.listen(1)
            print(f"Waiting for UAVHUD at 127.0.0.1:{port}", flush=True)
            client, _ = server.accept()
            cleanup.enter_context(client)
            client.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            mavlink = mavutil.mavlink.MAVLink(Writer(client.sendall), srcSystem=1, srcComponent=1)
        else:
            port = arguments.port or 14550
            link = mavutil.mavlink_connection(f"udpout:127.0.0.1:{port}",
                                              source_system=1, source_component=1)
            cleanup.callback(link.close)
            mavlink = link.mav
        transmit(mavlink)


if __name__ == "__main__":
    main()
