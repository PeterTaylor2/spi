# this code was originally written by ChatGPT-4 based on the user's request for a UDP log collector that accepts CSV payloads and writes them to disk,
# with specific behavior and features as described in the initial comment block.
#
# subsequently re-written by Claude Sonnet 5.5 medium after review

"""
UDP log collector that accepts JSON payloads and write them to disk in CSV format.

Each datagram is one JSON object with the fields user, computer, os, pid, context, function, count.
The datagram will be appended as one CSV row to
    <log_dir>/YYYY-MM-DD-<computer>-<os>.csv
with the columns timestamp,user,pid,context,function,count
(the same layout as the files the C++ library writes for dnLocal).

Design:
 - one thread receives datagrams and puts them on a queue, stamping each with its arrival time
 - one thread takes them off the queue and writes them, so rows are written in arrival order
 - on shutdown (Ctrl-C, SIGTERM, and Ctrl-Break on Windows) it stops receiving, reads whatever is
   still waiting in the socket, lets the writer finish the queue, and then exits
 - anything which cannot be stored is counted and logged, never silently ignored
"""

import argparse
import csv
import json
import logging
import os
import queue
import re
import signal
import socket
import sys
import threading
import time
from datetime import datetime, timezone

MAX_PACKET_SIZE = 64 * 1024         # 64 KiB
QUEUE_SIZE = 100000                 # datagrams waiting to be written
RECEIVE_BUFFER_SIZE = 4 * 1024 * 1024 # socket buffer - the defaults (64KB on Windows) overflow in bursts
HEADERS = ["timestamp", "user", "pid", "context", "function", "count"]
FIELDS = HEADERS[1:]
MAX_TEXT = 1000                     # longest text value we will store

_UNSAFE = re.compile(r"[^A-Za-z0-9._-]")


def safe_name(value, limit=64):
    """Makes a value from a packet safe to use as part of a file name."""
    return _UNSAFE.sub("_", str(value))[:limit]


def safe_cell(value):
    """Text values are shortened, and made harmless if a spreadsheet opens the file."""
    if isinstance(value, str):
        value = value[:MAX_TEXT]
        if value[:1] in ("=", "+", "-", "@"):
            value = "'" + value
        return value
    if isinstance(value, bool) or value is None:
        return ""
    if isinstance(value, float) and value.is_integer():
        return int(value)
    if isinstance(value, (int, float)):
        return value
    return str(value)[:MAX_TEXT]    # lists, objects


class UDPLogServer:
    def __init__(self, host, port, log_dir, utc=False):
        self.host = host
        self.port = port
        self.log_dir = os.path.abspath(log_dir)
        self.utc = utc
        os.makedirs(self.log_dir, exist_ok=True)

        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            # must be set before bind - the OS may grant less
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, RECEIVE_BUFFER_SIZE)
        except OSError as e:
            logging.warning("Could not set the receive buffer size: %s", e)
        self.sock.bind((host, port))
        self.sock.settimeout(0.5)           # so the receive loop notices a stop request

        self._queue = queue.Queue(maxsize=QUEUE_SIZE)
        self._running = threading.Event()
        self._stopped = False
        self._recv_thread = None
        self._write_thread = None

        # each counter is only changed by one thread
        self.received = 0                   # receive thread
        self.queue_full = 0                 # receive thread
        self.written = 0                    # writer thread
        self.rejected = 0                   # writer thread

        logging.info("Listening on %s:%d, logs -> %s", host, port, self.log_dir)
        logging.info("Listening on %s:%d, logs -> %s, receive buffer %d bytes", host, port, self.log_dir,
                     self.sock.getsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF))

    # ------------------------------------------------------------------ control

    def start(self):
        self._running.set()
        self._write_thread = threading.Thread(target=self._write_loop, name="udp-write", daemon=True)
        self._recv_thread = threading.Thread(target=self._recv_loop, name="udp-recv", daemon=True)
        self._write_thread.start()
        self._recv_thread.start()

    def stop(self):
        if self._stopped:
            return
        self._stopped = True

        self._running.clear()
        if self._recv_thread:
            self._recv_thread.join(timeout=5)

        self._drain_socket()                # datagrams which arrived but were not read yet
        self._queue.put(None)               # tells the writer there is nothing more
        if self._write_thread:
            self._write_thread.join(timeout=30)
        self.sock.close()

        logging.info("Server stopped: received %d, written %d, rejected %d, dropped (queue full) %d",
                     self.received, self.written, self.rejected, self.queue_full)

    # ------------------------------------------------------------------ receiving

    def _now(self):
        return datetime.now(timezone.utc) if self.utc else datetime.now()

    def _enqueue(self, data, addr):
        self.received += 1
        try:
            self._queue.put_nowait((self._now(), data, addr))
        except queue.Full:
            self.queue_full += 1
            if self.queue_full == 1 or self.queue_full % 1000 == 0:
                logging.warning("Queue full - %d datagrams dropped so far", self.queue_full)

    def _recv_loop(self):
        while self._running.is_set():
            try:
                data, addr = self.sock.recvfrom(MAX_PACKET_SIZE)
            except socket.timeout:
                continue
            except OSError as e:
                if not self._running.is_set():
                    break
                # for example a connection-reset error on Windows - not a reason to stop
                logging.error("Error receiving packet: %s", e)
                time.sleep(0.1)
                continue
            self._enqueue(data, addr)

    def _drain_socket(self):
        self.sock.settimeout(0.0)
        while True:
            try:
                data, addr = self.sock.recvfrom(MAX_PACKET_SIZE)
            except OSError:                 # nothing left (or the socket has a problem)
                break
            self._enqueue(data, addr)

    # ------------------------------------------------------------------ writing

    def _write_loop(self):
        while True:
            item = self._queue.get()
            if item is None:
                break
            try:
                self._store(*item)
            except Exception:
                self.rejected += 1
                logging.exception("Error storing a packet")

    def _reject(self, addr, reason, data):
        self.rejected += 1
        logging.warning("Rejected packet from %s:%d (%s): %r", addr[0], addr[1], reason, data[:200])

    def _csv_path(self, ts, computer, osName):
        parts = [ts.strftime("%Y-%m-%d")]
        for part in (safe_name(computer), safe_name(osName)):
            if part:
                parts.append(part)
        return os.path.join(self.log_dir, "-".join(parts) + ".csv")

    def _store(self, ts, data, addr):
        text = data.decode("utf-8", errors="replace")
        try:
            payload = json.loads(text)
        except ValueError:
            self._reject(addr, "not JSON", data)
            return
        if not isinstance(payload, dict):
            self._reject(addr, "not a JSON object", data)
            return
        function = payload.get("function")
        if not isinstance(function, str) or not function:
            self._reject(addr, "no function name", data)
            return

        path = self._csv_path(ts, payload.get("computer", ""), payload.get("os", ""))
        is_new = not os.path.exists(path) or os.path.getsize(path) == 0

        # the file is opened and closed for every packet: slow, but the row is on disk when this returns
        with open(path, "a", newline="", encoding="utf-8") as f:
            writer = csv.writer(f, lineterminator="\n")
            if is_new:
                writer.writerow(HEADERS)
            row = [ts.isoformat(sep=" ", timespec="seconds")]
            for k in FIELDS:
                row.append(safe_cell(payload.get(k, "")))
            writer.writerow(row)
        self.written += 1
        logging.debug("Stored %s from %s:%d", function, addr[0], addr[1])


def run_cli(argv=None):
    parser = argparse.ArgumentParser(description="UDP JSON log collector")
    parser.add_argument("--host", default="0.0.0.0", help="Host to bind (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=5140, help="UDP port to bind (default: 5140)")
    parser.add_argument("--log-dir", default="./logs", help="Directory to store logs (default: ./logs)")
    parser.add_argument("--utc", action="store_true", help="Write timestamps (and choose file dates) in UTC instead of local time")
    parser.add_argument("--debug", action="store_true", help="Enable debug logging")
    args = parser.parse_args(argv)

    logging.basicConfig(level=logging.DEBUG if args.debug else logging.INFO,
                        format="%(asctime)s %(levelname)s %(message)s")

    try:
        server = UDPLogServer(args.host, args.port, args.log_dir, utc=args.utc)
    except OSError as e:
        logging.error("Cannot start on %s:%d: %s", args.host, args.port, e)
        return 1

    stop_event = threading.Event()

    def _signal_handler(signum, frame):
        logging.info("Received signal %s, shutting down...", signum)
        stop_event.set()                    # the main thread does the real work

    signal.signal(signal.SIGINT, _signal_handler)
    signal.signal(signal.SIGTERM, _signal_handler)
    if hasattr(signal, "SIGBREAK"):         # Windows: Ctrl-Break, which a parent can send to a child
        signal.signal(signal.SIGBREAK, _signal_handler)

    server.start()
    logging.info("UDP log collector started (press Ctrl-C to stop)")

    try:
        while not stop_event.is_set():
            stop_event.wait(0.5)
    finally:
        server.stop()
    return 0


if __name__ == "__main__":
    sys.exit(run_cli())
