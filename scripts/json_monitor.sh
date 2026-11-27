#!/usr/bin/env bash
python3 - "$@" <<'PY'
import argparse
import datetime as dt
import fcntl
import json
import math
import select
import socket
import struct
import sys
import time


parser = argparse.ArgumentParser(
    description="Monitor ENCOS JSON CMD and JSON TELE multicast UDP packets"
)
parser.add_argument("--cmd-group", default="229.26.100.21")
parser.add_argument("--cmd-port", type=int, default=5010)
parser.add_argument("--tele-group", default="229.26.100.21")
parser.add_argument("--tele-port", type=int, default=5011)
parser.add_argument("--group", help="Use one multicast group for both streams")
parser.add_argument("--port", type=int, help="Use one port for both streams")
parser.add_argument("--local-ip", help="Local IPv4 interface for both streams")
parser.add_argument("--cmd-local-ip", help="Local IPv4 interface for JSON CMD")
parser.add_argument("--tele-local-ip", help="Local IPv4 interface for JSON TELE")
parser.add_argument("--timeout", type=float, default=10.0,
                    help="Stop after this many seconds without packets; 0 waits forever")
parser.add_argument("--summary-only", action="store_true", help="Hide full JSON payloads")
args = parser.parse_args()

if args.group:
    args.cmd_group = args.tele_group = args.group
if args.port is not None:
    args.cmd_port = args.tele_port = args.port
if not 1 <= args.cmd_port <= 65535 or not 1 <= args.tele_port <= 65535:
    parser.error("ports must be in 1..65535")
if args.timeout < 0:
    parser.error("--timeout must be nonnegative")

expected_telemetry = [f"TMK52-{i}" for i in range(9, 20)]
expected_telemetry += [f"TMK54-{i}" for i in range(17, 26)]
wheels = (
    ("左前轮", 7, 8, 3, 13, "TMK54-17", "TMK54-21"),
    ("右前轮", 1, 2, 5, 17, "TMK54-18", "TMK54-22"),
    ("左后轮", 5, 6, 7, 21, "TMK54-19", "TMK54-23"),
    ("右后轮", 3, 4, 9, 25, "TMK54-20", "TMK54-24"),
)
command_speed_ids = (3, 5, 7, 9, 12, 16, 20, 24)


def local_addresses(override):
    if override:
        socket.inet_aton(override)
        return [override]
    addresses = []
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        for _, name in socket.if_nameindex():
            try:
                request = struct.pack("256s", name.encode()[:15])
                address = fcntl.ioctl(probe.fileno(), 0x8915, request)
                addresses.append(socket.inet_ntoa(address[20:24]))
            except OSError:
                continue
    return sorted(set(addresses))


def number(value):
    try:
        value = float(value)
        return value if math.isfinite(value) else None
    except (TypeError, ValueError):
        return None


def inspect(fields):
    if not isinstance(fields, list):
        return None, ["top-level JSON must be an array"], {}
    if not fields or not isinstance(fields[0], dict):
        return None, ["array is empty or first entry is not an object"], {}
    kind = "JSON CMD" if "id" in fields[0] else "JSON TELE" if "iD" in fields[0] else None
    if kind is None:
        return None, ["entries must have id or iD"], {}
    key = "id" if kind == "JSON CMD" else "iD"
    required = (
        {"id", "name", "remark", "unit", "value"}
        if kind == "JSON CMD"
        else {"iD", "name", "measure", "receiverTime", "satelliteTime", "value"}
    )
    expected = list(range(1, 26)) if kind == "JSON CMD" else expected_telemetry
    errors = []
    values = {}
    actual = []
    for index, field in enumerate(fields):
        if not isinstance(field, dict):
            errors.append(f"entry {index} is not an object")
            continue
        missing = required - field.keys()
        if missing:
            errors.append(f"entry {index} missing {', '.join(sorted(missing))}")
        identifier = field.get(key)
        actual.append(identifier)
        if identifier in values:
            errors.append(f"duplicate {key} {identifier!r}")
        values[identifier] = field
        if kind == "JSON TELE" and not missing:
            try:
                received = dt.datetime.strptime(
                    field["receiverTime"], "%Y-%m-%d %H:%M:%S.%f"
                )
                satellite = dt.datetime.strptime(
                    field["satelliteTime"], "%Y-%m-%d %H:%M:%S.%f"
                )
                if (received - satellite).total_seconds() != 3:
                    errors.append(f"{identifier}: satelliteTime differs by more than 3 s")
            except (TypeError, ValueError):
                errors.append(f"{identifier}: invalid timestamp")
    if actual != expected:
        errors.append(f"expected {len(expected)} ordered {kind} IDs")
    if kind == "JSON CMD":
        for identifier in command_speed_ids:
            field = values.get(identifier)
            if field is not None and field.get("unit") != "°/s":
                errors.append(f"command {identifier}: expected speed unit °/s")
    return kind, errors, values


def print_summary(kind, values):
    if kind == "JSON CMD":
        duration = values.get(1, {}).get("value")
        print(f"  指令执行时长: {duration} s")
        for wheel, drive, steer, speed_id, angle_id, _, _ in wheels:
            speed = number(values.get(speed_id, {}).get("value"))
            angle = number(values.get(angle_id, {}).get("value"))
            speed_text = (
                f"{speed:+.3f} °/s ({speed / 6:+.3f} rpm)"
                if speed is not None else "invalid"
            )
            steer_speed = number(values.get(angle_id - 1, {}).get("value"))
            steer_speed_text = (
                f"{steer_speed:+.3f} °/s ({steer_speed / 6:+.3f} rpm)"
                if steer_speed is not None else "invalid"
            )
            angle_text = f"{angle:+.3f}°" if angle is not None else "invalid"
            print(f"  {wheel} CAN {drive} command: {speed_text}; "
                  f"CAN {steer} speed: {steer_speed_text}, target: {angle_text}")
    elif kind == "JSON TELE":
        x = values.get("TMK52-9", {}).get("value")
        y = values.get("TMK52-10", {}).get("value")
        heading = values.get("TMK52-15", {}).get("value")
        distance = values.get("TMK52-19", {}).get("value")
        print(f"  Position X={x} m, Y={y} m, heading={heading}°, distance={distance} m")
        for wheel, drive, steer, _, _, speed_id, angle_id in wheels:
            speed = number(values.get(speed_id, {}).get("value"))
            angle = number(values.get(angle_id, {}).get("value"))
            speed_text = f"{speed:+.3f} °/s ({speed / 6:+.3f} rpm)" if speed is not None else "invalid"
            angle_text = f"{angle:+.3f}°" if angle is not None else "invalid"
            print(f"  {wheel} CAN {drive} measured: {speed_text}; "
                  f"CAN {steer} measured: {angle_text}")


sockets = {}
memberships = set()
try:
    streams = (
        ("JSON CMD", args.cmd_group, args.cmd_port,
         args.cmd_local_ip or args.local_ip),
        ("JSON TELE", args.tele_group, args.tele_port,
         args.tele_local_ip or args.local_ip),
    )
    for label, group, port, override in streams:
        group_address = socket.inet_aton(group)
        if not 224 <= group_address[0] <= 239:
            parser.error(f"{label}: {group} is not an IPv4 multicast address")
        local_ips = local_addresses(override)
        if not local_ips:
            raise OSError("No local IPv4 interface found; pass --local-ip")
        if port not in sockets:
            receiver = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
            receiver.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            receiver.bind(("", port))
            sockets[port] = receiver
        for local_ip in local_ips:
            membership_key = (port, group, local_ip)
            if membership_key in memberships:
                continue
            membership = group_address + socket.inet_aton(local_ip)
            try:
                sockets[port].setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, membership)
            except OSError as exc:
                if override:
                    raise
                print(f"{label}: skipped {local_ip}: {exc}", file=sys.stderr)
                continue
            memberships.add(membership_key)
            print(f"{label}: joined {group}:{port} on {local_ip}", flush=True)
        if not any(key[0] == port and key[1] == group for key in memberships):
            raise OSError(f"Could not join {group}:{port} on any local interface")

    print("Listening. Click Start JSON CMD and Start JSON TELE in the Qt UI; Ctrl+C stops.", flush=True)
    last_packet = time.monotonic()
    while True:
        remaining = None if args.timeout == 0 else max(
            0, args.timeout - (time.monotonic() - last_packet)
        )
        readable, _, _ = select.select(list(sockets.values()), [], [], remaining)
        if not readable:
            print(f"No packets received for {args.timeout:g} seconds.")
            break
        for receiver in readable:
            data, address = receiver.recvfrom(65535)
            last_packet = time.monotonic()
            try:
                fields = json.loads(data)
            except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                print(f"From {address}: invalid JSON: {exc}", flush=True)
                continue
            kind, errors, values = inspect(fields)
            count = len(fields) if isinstance(fields, list) else "invalid"
            print(f"\n{kind or 'UNKNOWN'} from {address}: {count} entries, "
                  f"schema {'PASS' if not errors else 'FAIL'}", flush=True)
            for error in errors:
                print(f"  ERROR: {error}")
            print_summary(kind, values)
            if not args.summary_only:
                print(json.dumps(fields, ensure_ascii=False, indent=2))
            sys.stdout.flush()
except KeyboardInterrupt:
    print("\nStopped.")
except OSError as exc:
    print(f"Cannot listen for JSON UDP: {exc}", file=sys.stderr)
    sys.exit(1)
finally:
    for receiver in sockets.values():
        receiver.close()
PY
