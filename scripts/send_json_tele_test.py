#!/usr/bin/env python3
"""Send sample ENCOS JSON TELE multicast packets for receiver testing."""

import argparse
import datetime as dt
import ipaddress
import json
import math
import socket
import time


WHEELS = ("左前轮", "右前轮", "左后轮", "右后轮")
BODY_NAMES = (
    "车位置Z",
    "车纵向速度",
    "车横向速度",
    "车合速度",
    "车偏航角",
    "车俯仰角",
    "车滚转角",
    "车航向角",
)


def timestamp(value):
    return value.strftime("%Y-%m-%d %H:%M:%S.%f")[:-3]


def make_telemetry(packet_index, now=None):
    now = now or dt.datetime.now()
    seconds = packet_index * 0.1
    satellite_time = now - dt.timedelta(seconds=3)
    fields = []

    def add(identifier, name, measure, value):
        fields.append(
            {
                "iD": identifier,
                "name": name,
                "measure": measure,
                "receiverTime": timestamp(now),
                "satelliteTime": timestamp(satellite_time),
                "value": value,
            }
        )

    add("TMK52-9", "车位置X", "m", 1.0 + math.sin(seconds) * 0.5)
    add("TMK52-10", "车位置Y", "m", math.cos(seconds * 0.7) * 0.4)
    for index, name in enumerate(BODY_NAMES):
        identifier = 11 + index
        if identifier == 15:
            measure = "°"
            value = (math.sin(seconds * 0.5) * 30.0) % 360.0
        else:
            measure = "m" if identifier == 11 else (
                "m/s" if identifier < 15 else "rad"
            )
            value = math.sin(seconds * (0.25 + index * 0.03)) * (index + 1) * 0.1
        add(f"TMK52-{identifier}", name, measure, value)
    add("TMK52-19", "行驶里程", "m", packet_index * 0.01)

    for index, wheel in enumerate(WHEELS):
        speed = 15.0 + math.sin(seconds + index * 0.7) * 8.0
        add(f"TMK54-{17 + index}", wheel + "转速实测值", "°/s", speed)
    for index, wheel in enumerate(WHEELS):
        angle = math.sin(seconds * 0.6 + index * 0.5) * 20.0
        add(f"TMK54-{21 + index}", wheel + "转向实测值", "°", angle)
    add("TMK54-25", "当前转向模式", "", "直行")
    return fields


def parse_args():
    parser = argparse.ArgumentParser(
        description="Broadcast sample JSON TELE data to an IPv4 multicast group."
    )
    parser.add_argument("--group", default="229.26.100.21", help="Multicast IPv4 group")
    parser.add_argument("--port", type=int, default=5011, help="Multicast UDP port")
    parser.add_argument(
        "--interface",
        help="Local IPv4 address to send on, for example 192.168.1.20",
    )
    parser.add_argument(
        "--interval", type=float, default=0.1, help="Seconds between packets (default: 0.1)"
    )
    parser.add_argument(
        "--count", type=int, default=0, help="Packets to send; 0 sends until Ctrl+C"
    )
    parser.add_argument("--ttl", type=int, default=1, help="Multicast TTL (default: 1)")
    args = parser.parse_args()

    try:
        group = ipaddress.ip_address(args.group)
    except ValueError as exc:
        parser.error(f"invalid multicast group: {exc}")
    if group.version != 4 or not group.is_multicast:
        parser.error("--group must be an IPv4 multicast address")
    if not 1 <= args.port <= 65535:
        parser.error("--port must be in 1..65535")
    if args.interval <= 0:
        parser.error("--interval must be greater than zero")
    if args.count < 0:
        parser.error("--count must be nonnegative")
    if not 0 <= args.ttl <= 255:
        parser.error("--ttl must be in 0..255")
    if args.interface:
        try:
            interface = ipaddress.ip_address(args.interface)
        except ValueError as exc:
            parser.error(f"invalid interface IPv4 address: {exc}")
        if interface.version != 4:
            parser.error("--interface must be an IPv4 address")
    return args


def main():
    args = parse_args()
    destination = (args.group, args.port)
    packet_index = 0

    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP) as sender:
        sender.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, args.ttl)
        if args.interface:
            sender.setsockopt(
                socket.IPPROTO_IP,
                socket.IP_MULTICAST_IF,
                socket.inet_aton(args.interface),
            )

        print(
            f"Sending JSON TELE to {args.group}:{args.port}; "
            f"interval={args.interval:g}s; Ctrl+C to stop",
            flush=True,
        )
        try:
            while args.count == 0 or packet_index < args.count:
                payload = json.dumps(
                    make_telemetry(packet_index),
                    ensure_ascii=False,
                    separators=(",", ":"),
                ).encode("utf-8")
                sender.sendto(payload, destination)
                packet_index += 1
                print(f"sent packet {packet_index}: {len(payload)} bytes", flush=True)
                if args.count == 0 or packet_index < args.count:
                    time.sleep(args.interval)
        except KeyboardInterrupt:
            print("\nStopped.", flush=True)


if __name__ == "__main__":
    main()
