#!/usr/bin/env python3
"""V6A/V6A2 overnight AX.25 UI / KISS link benchmark.

Run one instance at each end. --send enables test traffic; without it the
program is a responder/monitor. Add --send at both ends for duplex traffic.
TCP needs only Python 3. USB also needs pyserial.

The payload protocol is private to this benchmark but remains inside ordinary
AX.25 UI frames (control 0x03, PID 0xF0). No modem firmware changes are needed.
"""

import argparse
import base64
import json
import os
import re
import select
import signal
import socket
import ssl
import struct
import sys
import time
import urllib.request
import zlib
from collections import defaultdict
from dataclasses import dataclass, field
from datetime import datetime, timezone
from hashlib import sha256
from pathlib import Path

try:
    import serial
except ImportError:
    serial = None

FEND, FESC, TFEND, TFESC = 0xC0, 0xDB, 0xDC, 0xDD
RETURN_FRAME = bytes((FEND, 0xFF, FEND))
UI_CONTROL, NO_LAYER3_PID = 0x03, 0xF0
MAX_INFO, MAX_KISS_DATA = 256, 4096
MAGIC, VERSION = b"V6B1", 1
DATA, ACK = 1, 2
HEADER = struct.Struct("!4sBBIIQHI")
MAX_BODY = MAX_INFO - HEADER.size
MIXED_SIZES = (0, 1, 2, 7, 15, 16, 31, 32, 63, 64, 95, 127, 128,
               159, 191, 207, 215, 223, MAX_BODY)
PATTERNS = ("prbs", "escapes", "counter", "zeros", "ones")


def utc_now():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds")


def parse_duration(value):
    match = re.fullmatch(r"\s*(\d+(?:\.\d+)?)\s*([smhd]?)\s*", value.lower())
    if not match:
        raise argparse.ArgumentTypeError("use seconds or a suffix such as 30m, 8h, 1d")
    scale = {"": 1, "s": 1, "m": 60, "h": 3600, "d": 86400}[match.group(2)]
    return float(match.group(1)) * scale


def parse_sizes(value):
    if value.lower() == "mixed":
        return list(MIXED_SIZES)
    sizes = []
    try:
        for item in value.split(","):
            item = item.strip()
            if "-" in item:
                first, last = (int(part) for part in item.split("-", 1))
                if last < first or last - first > MAX_BODY:
                    raise ValueError
                sizes.extend(range(first, last + 1))
            else:
                sizes.append(int(item))
    except ValueError:
        raise argparse.ArgumentTypeError("use mixed, comma-separated sizes, or ranges such as 0,1,32-64,224")
    if not sizes or any(size < 0 or size > MAX_BODY for size in sizes):
        raise argparse.ArgumentTypeError(f"body sizes must be 0 through {MAX_BODY}")
    return sizes


def normalise_call(value):
    match = re.fullmatch(r"([A-Za-z0-9]{1,6})(?:-([0-9]{1,2}))?", value)
    if not match:
        raise ValueError("use 1-6 letters/digits and optional SSID -0 through -15")
    base, ssid = match.group(1).upper(), int(match.group(2) or 0)
    if ssid > 15:
        raise ValueError("SSID must be 0 through 15")
    return base, ssid


def display_call(base, ssid):
    return f"{base}-{ssid}" if ssid else base


def canonical_call(value):
    return display_call(*normalise_call(value))


def encode_address(value, last):
    base, ssid = normalise_call(value)
    shifted = [(ord(char) << 1) & 0xFE for char in base.ljust(6)]
    return bytes(shifted + [0x60 | (ssid << 1) | (1 if last else 0)])


def decode_address(data):
    base = "".join(chr((byte >> 1) & 0x7F) for byte in data[:6]).strip()
    return display_call(base, (data[6] >> 1) & 0x0F)


def build_ui_frame(src, dst, payload):
    if not 1 <= len(payload) <= MAX_INFO:
        raise ValueError(f"AX.25 information must contain 1 through {MAX_INFO} bytes")
    return (encode_address(dst, False) + encode_address(src, True) +
            bytes((UI_CONTROL, NO_LAYER3_PID)) + payload)


def parse_ax25(frame):
    addresses, pos = [], 0
    while len(addresses) < 10:
        if pos + 7 > len(frame):
            raise ValueError("truncated AX.25 address field")
        addresses.append(decode_address(frame[pos:pos + 7]))
        last = bool(frame[pos + 6] & 1)
        pos += 7
        if last:
            break
    else:
        raise ValueError("unterminated AX.25 address field")
    if len(addresses) < 2 or pos >= len(frame):
        raise ValueError("missing AX.25 addresses or control")
    control = frame[pos]
    pos += 1
    pid = None
    if not (control & 1) or control == UI_CONTROL:
        if pos >= len(frame):
            raise ValueError("missing AX.25 PID")
        pid = frame[pos]
        pos += 1
    return addresses, control, pid, frame[pos:]


def kiss_escape(data):
    return data.replace(bytes((FESC,)), bytes((FESC, TFESC))).replace(
        bytes((FEND,)), bytes((FESC, TFEND)))


def wrap_kiss(ax25_frame, port=0):
    return bytes((FEND, (port & 0x0F) << 4)) + kiss_escape(ax25_frame) + bytes((FEND,))


class KissDecoder:
    def __init__(self):
        self.active = False
        self.command = None
        self.escaped = False
        self.data = bytearray()

    def feed(self, incoming):
        output = []
        for value in incoming:
            if value == FEND:
                if self.active and self.command is not None and self.data:
                    output.append(("frame", self.command, bytes(self.data)))
                self.active, self.command, self.escaped = True, None, False
                self.data.clear()
                continue
            if not self.active:
                continue
            if self.command is None:
                self.command = value
                continue
            if self.escaped:
                self.escaped = False
                if value == TFEND:
                    self.data.append(FEND)
                elif value == TFESC:
                    self.data.append(FESC)
                else:
                    output.append(("error", f"invalid KISS escape DB {value:02X}", None))
                continue
            if value == FESC:
                self.escaped = True
            else:
                self.data.append(value)
            if len(self.data) > MAX_KISS_DATA:
                output.append(("error", "oversize KISS frame discarded", None))
                self.active, self.escaped = False, False
                self.data.clear()
        return output


def parse_tcp_endpoint(value):
    host, separator, port_text = value.rpartition(":")
    if not separator or not host:
        raise ValueError("--tcp must be HOST:PORT, for example 192.168.88.1:8001")
    port = int(port_text)
    if not 1 <= port <= 65535:
        raise ValueError("TCP port must be 1 through 65535")
    return host, port


def fetch_tcp_status(host, timeout=3):
    context = ssl._create_unverified_context()
    with urllib.request.urlopen(f"https://{host}/status.json", context=context,
                                timeout=timeout) as response:
        return json.load(response)


def discover_usb_source(port):
    if serial is None:
        raise RuntimeError("USB mode needs pyserial: python3 -m pip install pyserial")
    with serial.Serial(port, 115200, timeout=0.1, write_timeout=2) as ser:
        ser.reset_input_buffer()
        ser.write(b"\r\n/status\n")
        ser.flush()
        output = bytearray()
        deadline = time.monotonic() + 2.5
        while time.monotonic() < deadline:
            output.extend(ser.read(ser.in_waiting or 1))
            match = re.search(rb"Source / destination:\s*([A-Z0-9]{1,6})", output)
            if match:
                return match.group(1).decode("ascii")
    raise RuntimeError("could not read active /src; reset the modem or specify --src")


def make_body(pattern, stream_id, sequence, length):
    if pattern == "mixed":
        pattern = PATTERNS[sequence % len(PATTERNS)]
    if pattern == "zeros":
        return bytes(length)
    if pattern == "ones":
        return b"\xFF" * length
    if pattern == "counter":
        return bytes((sequence + index) & 0xFF for index in range(length))
    if pattern == "escapes":
        alphabet = b"\xC0\xDB\xC0\xDB\x00\xFF\x55\xAA"
        return bytes(alphabet[(sequence + index) % len(alphabet)] for index in range(length))
    seed = struct.pack("!II", stream_id, sequence)
    output = bytearray()
    block = 0
    while len(output) < length:
        output.extend(sha256(seed + struct.pack("!I", block)).digest())
        block += 1
    return bytes(output[:length])


def pack_header(frame_type, stream_id, sequence, sent_ns, body_length, crc):
    return HEADER.pack(MAGIC, VERSION, frame_type, stream_id, sequence,
                       sent_ns, body_length, crc)


def unpack_header(info):
    if len(info) < HEADER.size:
        raise ValueError(f"short benchmark header: {len(info)} bytes")
    magic, version, frame_type, stream_id, sequence, sent_ns, body_length, crc = HEADER.unpack(
        info[:HEADER.size])
    if magic != MAGIC:
        raise ValueError("wrong benchmark magic")
    if version != VERSION:
        raise ValueError(f"unsupported benchmark version {version}")
    return frame_type, stream_id, sequence, sent_ns, body_length, crc


class SerialTransport:
    name = "USB"

    def __init__(self, port, already_kiss):
        self.port, self.already_kiss = port, already_kiss
        self.ser = None

    @property
    def endpoint(self):
        return self.port

    def connect(self):
        if serial is None:
            raise RuntimeError("USB mode needs pyserial: python3 -m pip install pyserial")
        self.ser = serial.Serial(self.port, 115200, timeout=0, write_timeout=2)
        if not self.already_kiss:
            self.ser.reset_input_buffer()
            self.ser.write(RETURN_FRAME + b"\r\n/kiss\r\n")
            self.ser.flush()
            time.sleep(0.2)
            self.ser.reset_input_buffer()

    def read(self):
        return self.ser.read(self.ser.in_waiting or 1)

    def write(self, data):
        self.ser.write(data)
        self.ser.flush()

    def close(self, graceful=False):
        if not self.ser:
            return ""
        status = ""
        try:
            if graceful and not self.already_kiss:
                self.ser.write(RETURN_FRAME)
                self.ser.flush()
                time.sleep(0.2)
                self.ser.timeout = 0.1
                self.ser.write(b"/status\n")
                self.ser.flush()
                output = bytearray()
                deadline, last_data = time.monotonic() + 2.5, time.monotonic()
                while time.monotonic() < deadline and time.monotonic() - last_data < 0.5:
                    data = self.ser.read(self.ser.in_waiting or 1)
                    if data:
                        output.extend(data)
                        last_data = time.monotonic()
                status = output.decode("utf-8", errors="replace")
        except (OSError, serial.SerialException):
            pass
        finally:
            self.ser.close()
            self.ser = None
        return status


class TcpTransport:
    name = "TCP"

    def __init__(self, host, port):
        self.host, self.port = host, port
        self.sock = None

    @property
    def endpoint(self):
        return f"{self.host}:{self.port}"

    def connect(self):
        self.sock = socket.create_connection((self.host, self.port), timeout=5)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.sock.setblocking(False)

    def read(self):
        try:
            data = self.sock.recv(8192)
            if not data:
                raise ConnectionError("KISS-TCP server closed the connection")
            return data
        except BlockingIOError:
            return b""

    def write(self, data):
        view = memoryview(data)
        deadline = time.monotonic() + 5
        while view:
            try:
                sent = self.sock.send(view)
                if sent == 0:
                    raise ConnectionError("KISS-TCP socket closed while sending")
                view = view[sent:]
            except BlockingIOError:
                if time.monotonic() >= deadline:
                    raise TimeoutError("KISS-TCP write timed out")
                select.select([], [self.sock.fileno()], [], 0.25)

    def close(self, graceful=False):
        if self.sock:
            self.sock.close()
            self.sock = None
        return ""


class EventLog:
    def __init__(self, directory):
        self.directory = Path(directory)
        self.directory.mkdir(parents=True, exist_ok=True)
        self.events_path = self.directory / "events.jsonl"
        self.events = self.events_path.open("a", encoding="utf-8", buffering=1)
        self.start_mono = time.monotonic()
        self.count = 0

    def event(self, kind, **fields):
        record = {"utc": utc_now(), "mono": round(time.monotonic() - self.start_mono, 6),
                  "event": kind, **fields}
        self.events.write(json.dumps(record, separators=(",", ":"), ensure_ascii=False) + "\n")
        self.count += 1
        if self.count % 1000 == 0:
            os.fsync(self.events.fileno())

    def save_status(self, label, status):
        path = self.directory / f"modem_status_{label}.txt"
        if isinstance(status, (dict, list)):
            path.write_text(json.dumps(status, indent=2, ensure_ascii=False), encoding="utf-8")
        else:
            path.write_text(status, encoding="utf-8")

    def save_summary(self, summary):
        temporary = self.directory / "summary.json.tmp"
        temporary.write_text(json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
        os.replace(temporary, self.directory / "summary.json")
        (self.directory / "latest_report.txt").write_text(human_report(summary), encoding="utf-8")

    def close(self):
        self.events.flush()
        os.fsync(self.events.fileno())
        self.events.close()


@dataclass
class Pending:
    sequence: int
    body: bytes
    crc: int
    first_sent: float = 0
    last_sent: float = 0
    deadline: float = 0
    attempts: int = 0
    timed_out: bool = False


@dataclass
class ReceiveStream:
    origin: str
    stream_id: int
    unique: int = 0
    duplicates: int = 0
    out_of_order: int = 0
    body_bytes: int = 0
    highest: int = 0
    seen: set = field(default_factory=set)

    def add(self, sequence, body_length):
        if sequence in self.seen:
            self.duplicates += 1
            return False
        self.seen.add(sequence)
        self.unique += 1
        self.body_bytes += body_length
        if self.highest and sequence < self.highest:
            self.out_of_order += 1
        self.highest = max(self.highest, sequence)
        return True

    def summary(self):
        return {"origin": self.origin, "stream_id": self.stream_id, "unique": self.unique,
                "duplicates": self.duplicates, "out_of_order": self.out_of_order,
                "body_bytes": self.body_bytes, "highest_sequence": self.highest,
                "estimated_missing": max(0, self.highest - self.unique)}


def percentile(sorted_values, fraction):
    if not sorted_values:
        return None
    position = (len(sorted_values) - 1) * fraction
    lower = int(position)
    upper = min(lower + 1, len(sorted_values) - 1)
    weight = position - lower
    return sorted_values[lower] * (1 - weight) + sorted_values[upper] * weight


def human_report(summary):
    counters = summary["counters"]
    rtt = summary["rtt_ms"]
    lines = [
        f"V6A2 link bench — {'FINAL' if summary['final'] else 'RUNNING'}",
        f"Run: {summary['run_name']}  {summary['source']} -> {summary['destination']}  {summary['endpoint']}",
        f"Elapsed: {summary['elapsed_seconds']:.1f} s; connected: {summary['connected_seconds']:.1f} s",
        f"TX unique/attempts: {counters['tx_unique']}/{counters['tx_attempts']}; "
        f"confirmed: {counters['acks']}; unconfirmed: {summary['unconfirmed']}; "
        f"unconfirmed rate: {summary['unconfirmed_percent']:.3f}%",
        f"Retries/timeouts/late ACKs: {counters['retries']}/{counters['timeouts']}/{counters['late_acks']}",
        f"RX unique/duplicates/out-of-order/CRC errors: {counters['rx_unique']}/"
        f"{counters['rx_duplicates']}/{counters['rx_out_of_order']}/{counters['rx_crc_errors']}",
        f"ACKs sent; foreign/malformed/KISS errors: {counters['tx_acks']}; "
        f"{counters['foreign_frames']}/{counters['malformed_frames']}/{counters['kiss_errors']}",
        f"Disconnects/reconnects: {counters['disconnects']}/{counters['reconnects']}",
    ]
    if rtt["count"]:
        lines.append(f"RTT ms min/mean/p50/p95/p99/max: {rtt['min']:.1f}/{rtt['mean']:.1f}/"
                     f"{rtt['p50']:.1f}/{rtt['p95']:.1f}/{rtt['p99']:.1f}/{rtt['max']:.1f}")
    return "\n".join(lines) + "\n"


class Benchmark:
    def __init__(self, args, transport, source, log):
        self.args, self.transport, self.source, self.log = args, transport, source, log
        self.destination = canonical_call(args.to)
        self.decoder = KissDecoder()
        self.stream_id = struct.unpack("!I", os.urandom(4))[0] or 1
        self.sequence = 0
        self.pending = {}
        self.awaiting = set()
        self.acknowledged = set()
        self.rtts = []
        self.rx_streams = {}
        counter_names = (
            "tx_unique", "tx_attempts", "tx_body_bytes", "acks", "retries", "timeouts",
            "late_acks", "duplicate_acks", "unknown_acks", "unexpected_acks", "rx_data",
            "rx_unique", "rx_duplicates", "rx_out_of_order", "rx_crc_errors",
            "rx_length_errors", "ignored_data", "tx_acks", "foreign_frames",
            "malformed_frames", "kiss_errors", "kiss_commands", "kiss_frames",
            "window_stalls", "disconnects", "reconnects")
        self.counters = defaultdict(int, {name: 0 for name in counter_names})
        self.started = time.monotonic()
        self.next_send = self.started
        self.confirmed_body_bytes = 0

    def send_attempt(self, key, now):
        pending = self.pending[key]
        if self.args.legacy_ping:
            info = f"PING {pending.sequence}".encode("ascii")
        else:
            header = pack_header(DATA, self.stream_id, pending.sequence, time.time_ns(),
                                 len(pending.body), pending.crc)
            info = header + pending.body
        frame = build_ui_frame(self.source, self.destination, info)
        pending.attempts += 1
        pending.last_sent = now
        pending.deadline = now + self.args.ack_timeout
        if pending.attempts == 1:
            pending.first_sent = now
        self.counters["tx_attempts"] += 1
        self.log.event("tx_data", stream=self.stream_id, sequence=pending.sequence,
                       attempt=pending.attempts, body_bytes=len(pending.body),
                       info_bytes=len(info), crc32=f"{pending.crc:08X}",
                       source=self.source, destination=self.destination,
                       mode="legacy" if self.args.legacy_ping else "binary",
                       ax25_hex=frame.hex())
        self.transport.write(wrap_kiss(frame, self.args.kiss_port))

    def new_data(self, now):
        self.sequence = (self.sequence + 1) & 0xFFFFFFFF or 1
        size = 0 if self.args.legacy_ping else self.args.sizes[(self.sequence - 1) % len(self.args.sizes)]
        body = make_body(self.args.pattern, self.stream_id, self.sequence, size)
        key = (self.stream_id, self.sequence)
        self.pending[key] = Pending(self.sequence, body, zlib.crc32(body) & 0xFFFFFFFF)
        self.awaiting.add(key)
        self.counters["tx_unique"] += 1
        self.counters["tx_body_bytes"] += len(body)
        self.send_attempt(key, now)

    def send_ack(self, origin, stream_id, sequence, sent_ns, body_length, crc):
        header = pack_header(ACK, stream_id, sequence, sent_ns, body_length, crc)
        frame = build_ui_frame(self.source, origin, header)
        self.transport.write(wrap_kiss(frame, self.args.kiss_port))
        self.counters["tx_acks"] += 1
        self.log.event("tx_ack", to=origin, stream=stream_id, sequence=sequence)

    def handle_ack(self, origin, stream_id, sequence, now):
        if self.destination != "CQ" and origin != self.destination:
            self.counters["unexpected_acks"] += 1
            self.log.event("unexpected_ack", origin=origin, stream=stream_id, sequence=sequence)
            return
        key = (stream_id, sequence)
        pending = self.pending.pop(key, None)
        if pending is None:
            if key in self.acknowledged:
                self.counters["duplicate_acks"] += 1
                self.log.event("duplicate_ack", origin=origin, stream=stream_id, sequence=sequence)
            else:
                self.counters["unknown_acks"] += 1
                self.log.event("unknown_ack", origin=origin, stream=stream_id, sequence=sequence)
            return
        self.awaiting.discard(key)
        self.acknowledged.add(key)
        rtt_ms = (now - pending.last_sent) * 1000
        self.rtts.append(rtt_ms)
        self.counters["acks"] += 1
        self.confirmed_body_bytes += len(pending.body)
        if pending.timed_out:
            self.counters["late_acks"] += 1
        self.log.event("rx_ack", origin=origin, stream=stream_id, sequence=sequence,
                       attempt=pending.attempts, rtt_ms=round(rtt_ms, 3),
                       total_ms=round((now - pending.first_sent) * 1000, 3),
                       late=pending.timed_out)

    def handle_data(self, origin, destination, stream_id, sequence, sent_ns,
                    body_length, expected_crc, body, now):
        actual_crc = zlib.crc32(body) & 0xFFFFFFFF
        self.counters["rx_data"] += 1
        if len(body) != body_length:
            self.counters["rx_length_errors"] += 1
            self.log.event("rx_length_error", origin=origin, stream=stream_id,
                           sequence=sequence, declared=body_length, actual=len(body))
            return
        if actual_crc != expected_crc:
            self.counters["rx_crc_errors"] += 1
            self.log.event("rx_crc_error", origin=origin, stream=stream_id, sequence=sequence,
                           expected=f"{expected_crc:08X}", actual=f"{actual_crc:08X}")
            return
        if destination not in (self.source, "CQ"):
            self.counters["ignored_data"] += 1
            self.log.event("ignored_data", origin=origin, destination=destination,
                           stream=stream_id, sequence=sequence)
            return
        stream_key = (origin, stream_id)
        if stream_key not in self.rx_streams:
            self.rx_streams[stream_key] = ReceiveStream(origin, stream_id)
            self.log.event("rx_stream_start", origin=origin, stream=stream_id)
        stream = self.rx_streams[stream_key]
        unique = stream.add(sequence, len(body))
        self.counters["rx_duplicates" if not unique else "rx_unique"] += 1
        self.counters["rx_out_of_order"] = sum(item.out_of_order for item in self.rx_streams.values())
        self.log.event("rx_data", origin=origin, stream=stream_id, sequence=sequence,
                       body_bytes=len(body), crc32=f"{actual_crc:08X}", duplicate=not unique)
        # Duplicates must be ACKed again: the previous ACK may have been lost.
        self.send_ack(origin, stream_id, sequence, sent_ns, body_length, expected_crc)

    def handle_ax25(self, frame, port, now):
        try:
            addresses, control, pid, info = parse_ax25(frame)
        except ValueError as exc:
            self.counters["malformed_frames"] += 1
            self.log.event("malformed_ax25", error=str(exc), raw_b64=base64.b64encode(frame).decode())
            return
        origin, destination = addresses[1], addresses[0]
        if self.args.legacy_ping and control == UI_CONTROL and pid == NO_LAYER3_PID:
            ping = re.fullmatch(rb"PING ([0-9]{1,10})", info)
            pong = re.fullmatch(rb"PONG ([0-9]{1,10})", info)
            if ping:
                sequence = int(ping.group(1))
                self.counters["rx_data"] += 1
                self.counters["rx_unique"] += 1
                self.log.event("rx_legacy_ping", origin=origin, destination=destination,
                               sequence=sequence, ax25_hex=frame.hex())
                reply = build_ui_frame(self.source, origin, f"PONG {sequence}".encode("ascii"))
                self.transport.write(wrap_kiss(reply, self.args.kiss_port))
                self.counters["tx_acks"] += 1
                self.log.event("tx_legacy_pong", to=origin, sequence=sequence,
                               ax25_hex=reply.hex())
                return
            if pong:
                sequence = int(pong.group(1))
                self.handle_ack(origin, self.stream_id, sequence, now)
                return
        if control != UI_CONTROL or pid != NO_LAYER3_PID or not info.startswith(MAGIC):
            self.counters["foreign_frames"] += 1
            preview = info[:96]
            self.log.event("foreign_ax25", addresses=addresses, control=f"{control:02X}",
                           pid=None if pid is None else f"{pid:02X}", info_bytes=len(info),
                           text=preview.decode("utf-8", errors="replace"), hex=preview.hex())
            return
        try:
            frame_type, stream_id, sequence, sent_ns, body_length, crc = unpack_header(info)
            if frame_type == DATA:
                self.handle_data(origin, destination, stream_id, sequence, sent_ns,
                                 body_length, crc, info[HEADER.size:], now)
            elif frame_type == ACK:
                if len(info) != HEADER.size:
                    raise ValueError("ACK contains unexpected trailing data")
                self.handle_ack(origin, stream_id, sequence, now)
            else:
                raise ValueError(f"unknown benchmark frame type {frame_type}")
        except ValueError as exc:
            self.counters["malformed_frames"] += 1
            self.log.event("malformed_bench", origin=origin, destination=destination,
                           error=str(exc), info_hex=info[:256].hex())

    def receive(self, incoming, now):
        for kind, value, frame in self.decoder.feed(incoming):
            if kind == "error":
                self.counters["kiss_errors"] += 1
                self.log.event("kiss_error", error=value)
                continue
            command = value
            if (command & 0x0F) != 0:
                self.counters["kiss_commands"] += 1
                self.log.event("kiss_command", command=f"{command:02X}", data_hex=(frame or b"").hex())
                continue
            self.counters["kiss_frames"] += 1
            self.handle_ax25(frame, command >> 4, now)

    def tick(self, now, allow_new):
        for key in list(self.awaiting):
            pending = self.pending[key]
            if now < pending.deadline:
                continue
            pending.timed_out = True
            self.counters["timeouts"] += 1
            self.log.event("ack_timeout", stream=key[0], sequence=key[1],
                           attempt=pending.attempts)
            if pending.attempts <= self.args.retries:
                self.counters["retries"] += 1
                self.send_attempt(key, now)
            else:
                self.awaiting.discard(key)
                self.log.event("unconfirmed_so_far", stream=key[0], sequence=key[1])
                self.next_send = min(self.next_send, now)
        if not allow_new or not self.args.send:
            return
        if len(self.awaiting) >= self.args.max_outstanding:
            self.counters["window_stalls"] += 1
            return
        if now >= self.next_send:
            self.new_data(now)
            self.next_send = now + self.args.interval

    def summary(self, connected_seconds, final=False):
        ordered = sorted(self.rtts)
        rtt = {"count": len(ordered)}
        if ordered:
            rtt.update({"min": ordered[0], "mean": sum(ordered) / len(ordered),
                        "p50": percentile(ordered, 0.50), "p90": percentile(ordered, 0.90),
                        "p95": percentile(ordered, 0.95), "p99": percentile(ordered, 0.99),
                        "max": ordered[-1]})
        elapsed = time.monotonic() - self.started
        unconfirmed = len(self.pending)
        sent = self.counters["tx_unique"]
        return {
            "run_name": self.args.run_name, "final": final,
            "generated_utc": utc_now(), "source": self.source, "destination": self.destination,
            "endpoint": self.transport.endpoint, "transport": self.transport.name,
            "stream_id": self.stream_id, "elapsed_seconds": elapsed,
            "connected_seconds": connected_seconds,
            "counters": dict(self.counters), "confirmed_body_bytes": self.confirmed_body_bytes,
            "unconfirmed": unconfirmed,
            "unconfirmed_percent": 100 * unconfirmed / sent if sent else 0,
            "confirmed_goodput_body_bytes_per_second": self.confirmed_body_bytes / elapsed if elapsed else 0,
            "rtt_ms": rtt, "receive_streams": [stream.summary() for stream in self.rx_streams.values()],
            "configuration": {"send": self.args.send, "legacy_ping": self.args.legacy_ping,
                              "interval": self.args.interval,
                              "sizes": self.args.sizes, "pattern": self.args.pattern,
                              "retries": self.args.retries, "ack_timeout": self.args.ack_timeout,
                              "max_outstanding": self.args.max_outstanding},
        }

    def console_report(self, connected_seconds):
        counters = self.counters
        rtt_text = f" lastRTT={self.rtts[-1]:.0f}ms" if self.rtts else ""
        print(f"[{datetime.now().strftime('%H:%M:%S')}] TX {counters['tx_unique']} "
              f"ACK {counters['acks']} unconfirmed {len(self.pending)} "
              f"RX {counters['rx_unique']} dup {counters['rx_duplicates']} "
              f"CRCerr {counters['rx_crc_errors']} disc {counters['disconnects']}"
              f"{rtt_text} connected {connected_seconds:.0f}s", flush=True)


def build_parser():
    parser = argparse.ArgumentParser(
        description="Long-duration V6A/V6A2 AX.25 UI KISS benchmark with ACKs, CRCs and JSONL evidence.",
        epilog="""Examples:
  Receiver B:  %(prog)s --tcp 192.168.102.1:8001 --src ID0366 --duration 8h
  Sender A:    %(prog)s --port /dev/ttyACM0 --src ID0365 --to ID0366 --send --duration 8h
  Duplex:      add --send at both ends. Omit --src to discover the active modem identity.
  Stress:      --interval 0.1 --max-outstanding 8 --retries 1 --ack-timeout 3
""", formatter_class=argparse.RawDescriptionHelpFormatter)
    transport = parser.add_mutually_exclusive_group(required=True)
    transport.add_argument("--port", help="USB serial device, for example /dev/ttyACM0")
    transport.add_argument("--tcp", help="KISS-TCP endpoint, for example 192.168.88.1:8001")
    parser.add_argument("--src", help="source identity; default: query the modem")
    parser.add_argument("--ssid", type=int, default=0,
                        help="SSID added to a discovered source identity (default 0)")
    parser.add_argument("--to", default="CQ", help="destination identity (default CQ)")
    parser.add_argument("--already-kiss", action="store_true",
                        help="USB is already in KISS mode; requires --src and disables console /status")
    parser.add_argument("--kiss-port", type=int, default=0, help="KISS port 0-15 (default 0)")
    parser.add_argument("--send", action="store_true", help="generate traffic; otherwise respond and monitor")
    parser.add_argument("--legacy-ping", action="store_true",
                        help="use the original client's exact ASCII PING/PONG protocol for isolation testing")
    parser.add_argument("--duration", type=parse_duration, default=0.0,
                        help="traffic duration, for example 30m or 8h; default unlimited")
    parser.add_argument("--interval", type=float, default=1.0,
                        help="seconds between new frames when the window permits (default 1)")
    parser.add_argument("--sizes", type=parse_sizes, default=parse_sizes("mixed"),
                        help=f"mixed, list, or ranges; body bytes 0-{MAX_BODY} (default mixed)")
    parser.add_argument("--pattern", choices=("mixed",) + PATTERNS, default="mixed")
    parser.add_argument("--retries", type=int, default=0,
                        help="retransmissions after ACK timeout; 0 measures the raw link (default 0)")
    parser.add_argument("--ack-timeout", type=float, default=5.0, help="seconds (default 5)")
    parser.add_argument("--max-outstanding", type=int, default=1,
                        help="unacknowledged sequences allowed to occupy the send window (default 1)")
    parser.add_argument("--drain", type=float, default=15.0,
                        help="seconds to await final ACKs after duration (default 15)")
    parser.add_argument("--report-interval", type=float, default=60.0,
                        help="console/summary update seconds (default 60)")
    parser.add_argument("--reconnect-delay", type=float, default=5.0,
                        help="delay after transport failure (default 5)")
    parser.add_argument("--status-interval", type=float, default=300.0,
                        help="TCP HTTPS status polling seconds; 0 disables periodic polling (default 300)")
    parser.add_argument("--log-dir", help="output directory; default ./V6A2_bench_<run>")
    parser.add_argument("--run-name", help="run label used in logs")
    return parser


def resolve_source(args, tcp_host):
    discovered = not bool(args.src)
    initial_status = None
    if discovered:
        if args.port:
            if args.already_kiss:
                raise ValueError("--already-kiss requires --src because the text console is unavailable")
            source = discover_usb_source(args.port)
        else:
            initial_status = fetch_tcp_status(tcp_host)
            source = initial_status.get("src", "")
    else:
        source = args.src
    base, saved_ssid = normalise_call(source)
    if discovered and args.ssid:
        source = display_call(base, args.ssid)
    else:
        source = display_call(base, saved_ssid)
    return canonical_call(source), initial_status


def main():
    parser = build_parser()
    args = parser.parse_args()
    tcp_host = tcp_port = None
    try:
        if args.tcp:
            tcp_host, tcp_port = parse_tcp_endpoint(args.tcp)
        if not 0 <= args.ssid <= 15:
            raise ValueError("--ssid must be 0 through 15")
        if not 0 <= args.kiss_port <= 15:
            raise ValueError("--kiss-port must be 0 through 15")
        if args.already_kiss and not args.port:
            raise ValueError("--already-kiss is only valid with --port")
        if args.interval < 0 or args.duration < 0 or args.drain < 0:
            raise ValueError("interval, duration and drain cannot be negative")
        if args.ack_timeout <= 0.05 or args.report_interval <= 0 or args.reconnect_delay < 0:
            raise ValueError("invalid timeout/report/reconnect value")
        if not 0 <= args.retries <= 100 or not 1 <= args.max_outstanding <= 1024:
            raise ValueError("retries must be 0-100 and max-outstanding 1-1024")
        if args.status_interval < 0:
            raise ValueError("status-interval cannot be negative")
        canonical_call(args.to)
        source, initial_status = resolve_source(args, tcp_host)
    except Exception as exc:
        parser.error(str(exc))

    stamp = datetime.now(timezone.utc).strftime("%Y%m%d_%H%M%S")
    if not args.run_name:
        args.run_name = f"{stamp}_{source.replace('-', '_')}"
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", args.run_name):
        parser.error("--run-name may contain only letters, digits, dot, underscore and dash")
    log_dir = Path(args.log_dir) if args.log_dir else Path.cwd() / f"V6A2_bench_{args.run_name}"
    log = EventLog(log_dir)
    transport = (SerialTransport(args.port, args.already_kiss) if args.port
                 else TcpTransport(tcp_host, tcp_port))
    bench = Benchmark(args, transport, source, log)
    log.event("run_start", run_name=args.run_name, source=source, destination=args.to,
              endpoint=transport.endpoint, stream_id=bench.stream_id,
              configuration={key: value for key, value in vars(args).items() if key != "log_dir"},
              python=sys.version, header_bytes=HEADER.size)
    if initial_status is not None:
        log.event("modem_status", phase="discovery", status=initial_status)
        log.save_status("start", initial_status)

    print(f"Run {args.run_name}: {source} -> {canonical_call(args.to)} via {transport.endpoint}")
    print(f"Mode: {'sender + responder' if args.send else 'responder/monitor'}; "
          f"stream {bench.stream_id}; logs: {log_dir}")
    print("Ctrl-C stops cleanly. events.jsonl and summary.json are updated during the run.", flush=True)

    stop = False
    def request_stop(signum, frame):
        nonlocal stop
        stop = True
    old_int = signal.signal(signal.SIGINT, request_stop)
    old_term = signal.signal(signal.SIGTERM, request_stop)

    connected = False
    ever_connected = False
    connected_since = None
    connected_total = 0.0
    disconnect_started = time.monotonic()
    next_connect = time.monotonic()
    next_report = time.monotonic()
    next_status = time.monotonic()
    run_deadline = bench.started + args.duration if args.duration else None
    exit_code = 0

    def current_connected_seconds(now):
        return connected_total + (now - connected_since if connected else 0)

    def disconnect(now, reason):
        nonlocal connected, connected_since, connected_total, next_connect, disconnect_started
        if connected:
            connected_total += now - connected_since
            bench.counters["disconnects"] += 1
        connected = False
        connected_since = None
        disconnect_started = now
        bench.decoder = KissDecoder()
        log.event("transport_disconnected", reason=reason)
        transport.close(False)
        next_connect = now + args.reconnect_delay

    try:
        while not stop:
            now = time.monotonic()
            if run_deadline is not None and now >= run_deadline + args.drain:
                break
            if not connected and now >= next_connect:
                try:
                    transport.connect()
                    connected = True
                    connected_since = time.monotonic()
                    bench.decoder = KissDecoder()
                    if ever_connected:
                        bench.counters["reconnects"] += 1
                    ever_connected = True
                    log.event("transport_connected", reconnect=bench.counters["reconnects"] > 0)
                    print(f"Connected via {transport.endpoint}", flush=True)
                    if tcp_host:
                        try:
                            status = fetch_tcp_status(tcp_host)
                            log.event("modem_status", phase="connect", status=status)
                            log.save_status("start", status)
                        except Exception as exc:
                            log.event("status_error", error=str(exc))
                    next_status = time.monotonic() + args.status_interval
                except Exception as exc:
                    log.event("connect_error", error=str(exc))
                    transport.close(False)
                    next_connect = time.monotonic() + max(args.reconnect_delay, 0.2)
            if connected:
                try:
                    now = time.monotonic()
                    incoming = transport.read()
                    if incoming:
                        bench.receive(incoming, now)
                    allow_new = run_deadline is None or now < run_deadline
                    bench.tick(now, allow_new)
                    if tcp_host and args.status_interval and now >= next_status:
                        try:
                            status = fetch_tcp_status(tcp_host)
                            log.event("modem_status", phase="periodic", status=status)
                            log.save_status("latest", status)
                        except Exception as exc:
                            log.event("status_error", error=str(exc))
                        next_status = now + args.status_interval
                except (OSError, ConnectionError, TimeoutError) as exc:
                    disconnect(time.monotonic(), str(exc))
            now = time.monotonic()
            if now >= next_report:
                connected_seconds = current_connected_seconds(now)
                bench.console_report(connected_seconds)
                log.save_summary(bench.summary(connected_seconds))
                next_report = now + args.report_interval
            time.sleep(0.02)
    except Exception as exc:
        exit_code = 1
        log.event("fatal_error", error=str(exc))
        print(f"Fatal benchmark error: {exc}", file=sys.stderr)
    finally:
        now = time.monotonic()
        if connected:
            connected_total += now - connected_since
            connected = False
        if tcp_host and ever_connected:
            try:
                status = fetch_tcp_status(tcp_host)
                log.event("modem_status", phase="end", status=status)
                log.save_status("end", status)
            except Exception as exc:
                log.event("status_error", phase="end", error=str(exc))
        try:
            status = transport.close(graceful=ever_connected)
            if status:
                log.event("modem_status", phase="end", text=status)
                log.save_status("end", status)
        except Exception as exc:
            log.event("close_error", error=str(exc))
        summary = bench.summary(connected_total, final=True)
        summary["stop_reason"] = "operator" if stop else "duration/error"
        log.event("run_end", summary=summary)
        log.save_summary(summary)
        log.close()
        signal.signal(signal.SIGINT, old_int)
        signal.signal(signal.SIGTERM, old_term)
        print("\n" + human_report(summary), flush=True)
        print(f"Evidence saved in: {log_dir}", flush=True)
        if not ever_connected and exit_code == 0:
            exit_code = 3
    return exit_code


if __name__ == "__main__":
    sys.exit(main())
