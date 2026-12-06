#!/usr/bin/env python3
"""Local UDP Network Impairment Proxy for ACN1 Scenario 3 (Exact Random Jitter).

Clumsy 0.3 on Windows supports Lag, Drop, Out-of-order, and Bandwidth limits,
but has no native random jitter module. Point the Server to ports 6004/6006 and
run this proxy to forward to Client ports 5004/5006 with exact delay/jitter/loss.
Wireshark captures genuine impaired RTP datagrams on 127.0.0.1 ports 5004/5006.

Example (Scenario 3 - 30 ms Jitter):
    python tools/udp_jitter_proxy.py --delay-ms 50 --jitter-ms 30
"""

from __future__ import annotations

import argparse
import heapq
import random
import socket
import threading
import time
from dataclasses import dataclass


@dataclass(order=True)
class ScheduledDatagram:
    release_time: float
    seq: int
    payload: bytes
    dst_port: int


class UdpImpairmentProxy:
    """Forwards UDP datagrams with configurable delay, Gaussian jitter, loss, and bandwidth."""

    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.queue: list[ScheduledDatagram] = []
        self.lock = threading.Lock()
        self.counter = 0
        self.running = True
        self.tx_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.tokens_bytes = 64_000.0
        self.last_token_time = time.monotonic()

    def _compute_delay_sec(self) -> float:
        base_ms = max(0.0, self.args.delay_ms)
        jitter_ms = max(0.0, self.args.jitter_ms)
        if jitter_ms > 0.0:
            delta_ms = random.uniform(-jitter_ms, jitter_ms)
            if self.args.distribution == "normal":
                delta_ms = random.gauss(0.0, jitter_ms)
            base_ms = max(0.0, base_ms + delta_ms)
        if self.args.reorder_pct > 0.0 and random.random() * 100.0 < self.args.reorder_pct:
            base_ms += max(25.0, jitter_ms * 1.5)
        return base_ms / 1000.0

    def _consume_bandwidth(self, nbytes: int) -> bool:
        if self.args.bw_kbps <= 0:
            return True
        now = time.monotonic()
        rate_bps = (self.args.bw_kbps * 1000.0) / 8.0
        self.tokens_bytes = min(rate_bps * 0.25, self.tokens_bytes + (now - self.last_token_time) * rate_bps)
        self.last_token_time = now
        if self.tokens_bytes >= nbytes:
            self.tokens_bytes -= nbytes
            return True
        return False

    def _rx_worker(self, listen_port: int, dst_port: int, label: str) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.bind(("127.0.0.1", listen_port))
        sock.settimeout(0.2)
        print(f"[Proxy] {label}: 127.0.0.1:{listen_port} -> 127.0.0.1:{dst_port}")
        while self.running:
            try:
                data, _ = sock.recvfrom(65535)
            except TimeoutError:
                continue
            if self.args.loss_pct > 0.0 and random.random() * 100.0 < self.args.loss_pct:
                continue
            if not self._consume_bandwidth(len(data)):
                continue
            release_at = time.monotonic() + self._compute_delay_sec()
            with self.lock:
                self.counter += 1
                heapq.heappush(self.queue, ScheduledDatagram(release_at, self.counter, data, dst_port))
        sock.close()

    def _tx_worker(self) -> None:
        while self.running:
            now = time.monotonic()
            to_send: list[ScheduledDatagram] = []
            with self.lock:
                while self.queue and self.queue[0].release_time <= now:
                    to_send.append(heapq.heappop(self.queue))
            for item in to_send:
                self.tx_sock.sendto(item.payload, ("127.0.0.1", item.dst_port))
            time.sleep(0.001)

    def run(self) -> None:
        threads = [
            threading.Thread(target=self._rx_worker, args=(self.args.video_in, self.args.video_out, "Video RTP"), daemon=True),
            threading.Thread(target=self._rx_worker, args=(self.args.audio_in, self.args.audio_out, "Audio RTP"), daemon=True),
            threading.Thread(target=self._tx_worker, daemon=True),
        ]
        for t in threads:
            t.start()
        print(
            f"[Proxy] Active: delay={self.args.delay_ms}ms, jitter={self.args.jitter_ms}ms ({self.args.distribution}), "
            f"loss={self.args.loss_pct}%, reorder={self.args.reorder_pct}%, bw={self.args.bw_kbps}kbps"
        )
        print("[Proxy] Press Ctrl+C to stop.")
        try:
            while True:
                time.sleep(0.5)
        except KeyboardInterrupt:
            self.running = False
            print("\n[Proxy] Stopped.")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="ACN1 UDP Jitter & Impairment Proxy")
    parser.add_argument("--video-in", type=int, default=6004, help="Server video RTP target port")
    parser.add_argument("--video-out", type=int, default=5004, help="Client video RTP listen port")
    parser.add_argument("--audio-in", type=int, default=6006, help="Server audio RTP target port")
    parser.add_argument("--audio-out", type=int, default=5006, help="Client audio RTP listen port")
    parser.add_argument("--delay-ms", type=float, default=50.0, help="Base artificial delay in ms")
    parser.add_argument("--jitter-ms", type=float, default=30.0, help="Random jitter magnitude in ms (10, 30, 50)")
    parser.add_argument("--distribution", choices=["uniform", "normal"], default="uniform")
    parser.add_argument("--loss-pct", type=float, default=0.0, help="Packet loss percentage (0..100)")
    parser.add_argument("--reorder-pct", type=float, default=0.0, help="Packet reordering probability (0..100)")
    parser.add_argument("--bw-kbps", type=float, default=0.0, help="Bandwidth cap in kbps (0 = unlimited)")
    return parser.parse_args()


if __name__ == "__main__":
    UdpImpairmentProxy(parse_args()).run()
