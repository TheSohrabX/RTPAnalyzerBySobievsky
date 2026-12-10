#!/usr/bin/env python3
"""Generates publication-ready ACN1 report charts from exported Server & Client CSV logs.

Aggregates all 10 ACN1 Section 5 evaluation metrics across client_*.csv and matching
server_*.csv logs, emitting timeline PNGs and summary_metrics_table.csv.

Usage:
    python tools/generate_report_charts.py --input-dir experiments --output-dir report_charts
"""

from __future__ import annotations

import argparse
import csv
from pathlib import Path
from statistics import mean


def load_csv(path: Path) -> list[dict[str, str]]:
    with path.open("r", encoding="utf-8", newline="") as handle:
        return list(csv.DictReader(handle))


def col_float(rows: list[dict[str, str]], key: str) -> list[float]:
    return [float(r[key]) for r in rows if key in r and r[key] != ""]


def avg_or_zero(values: list[float], digits: int = 2) -> float:
    return round(mean(values), digits) if values else 0.0


def padded_upper(values: list[float], floor: float) -> float:
    peak = max(values) if values else 0.0
    return max(floor, peak * 1.18)


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate ACN1 evaluation charts from CSV telemetry.")
    parser.add_argument("--input-dir", type=Path, default=Path("experiments"))
    parser.add_argument("--output-dir", type=Path, default=Path("report_charts"))
    args = parser.parse_args()

    try:
        import matplotlib.pyplot as plt
    except ImportError:
        print("Install matplotlib first: pip install matplotlib")
        return

    args.output_dir.mkdir(parents=True, exist_ok=True)
    client_files = sorted(args.input_dir.glob("client_*.csv"))
    if not client_files:
        print(f"No client_*.csv files found in {args.input_dir}")
        return

    summary_rows: list[dict[str, str | float | int]] = []

    for csv_path in client_files:
        rows = load_csv(csv_path)
        if not rows:
            continue
        tag = csv_path.stem.removeprefix("client_")
        server_path = args.input_dir / f"server_{tag}.csv"
        server_rows = load_csv(server_path) if server_path.exists() else []

        ticks = col_float(rows, "tick_s")
        e2e = col_float(rows, "e2e_latency_ms")
        v_jitter = col_float(rows, "video_jitter_ms")
        a_jitter = col_float(rows, "audio_jitter_ms")
        occ = col_float(rows, "buf_occ_ms")
        tput = col_float(rows, "throughput_kbps")
        v_kbps = col_float(rows, "video_kbps")
        a_kbps = col_float(rows, "audio_kbps")
        v_pps = col_float(rows, "video_pps")
        a_pps = col_float(rows, "audio_pps")
        fps = col_float(rows, "rendered_fps")
        v_loss = col_float(rows, "video_loss_pct")
        a_loss = col_float(rows, "audio_loss_pct")
        client_cpu = col_float(rows, "client_cpu_pct")
        underflows = col_float(rows, "buf_underflows")

        srv_ticks = col_float(server_rows, "tick_s")
        srv_target_v = col_float(server_rows, "target_v_kbps")
        srv_actual_v = col_float(server_rows, "actual_v_kbps")
        srv_target_a = col_float(server_rows, "target_a_kbps")
        srv_actual_a = col_float(server_rows, "actual_a_kbps")
        srv_cpu = col_float(server_rows, "server_cpu_pct")

        summary_rows.append(
            {
                "scenario": tag,
                "avg_e2e_ms": avg_or_zero(e2e, 2),
                "avg_video_loss_pct": avg_or_zero(v_loss, 3),
                "avg_audio_loss_pct": avg_or_zero(a_loss, 3),
                "avg_video_jitter_ms": avg_or_zero(v_jitter, 2),
                "avg_audio_jitter_ms": avg_or_zero(a_jitter, 2),
                "avg_tput_kbps": avg_or_zero(tput, 1),
                "avg_video_kbps": avg_or_zero(v_kbps, 1),
                "avg_audio_kbps": avg_or_zero(a_kbps, 1),
                "avg_video_pps": avg_or_zero(v_pps, 1),
                "avg_audio_pps": avg_or_zero(a_pps, 1),
                "avg_buf_occ_ms": avg_or_zero(occ, 2),
                "total_underflows": int(underflows[-1]) if underflows else 0,
                "avg_fps": avg_or_zero(fps, 2),
                "target_enc_v_kbps": avg_or_zero(srv_target_v, 1),
                "actual_enc_v_kbps": avg_or_zero(srv_actual_v, 1),
                "target_enc_a_kbps": avg_or_zero(srv_target_a, 1),
                "actual_enc_a_kbps": avg_or_zero(srv_actual_a, 1),
                "avg_client_cpu_pct": avg_or_zero(client_cpu, 2),
                "avg_server_cpu_pct": avg_or_zero(srv_cpu, 2),
            }
        )

        fig, axes = plt.subplots(3, 1, figsize=(10.5, 8.5), sharex=True)
        fig.suptitle(f"ACN1 Telemetry Timeline - {tag}", fontsize=13, fontweight="bold")

        axes[0].plot(ticks, e2e, label="E2E Latency (ms)", color="#1f77b4", linewidth=1.8)
        axes[0].plot(ticks, occ, label="Buffer Occupancy (ms)", color="#17becf", linewidth=1.8)
        axes[0].plot(ticks, v_jitter, label="Interarrival Jitter (ms)", color="#ff7f0e", linewidth=1.8)
        axes[0].set_ylim(0.0, padded_upper(e2e + occ + v_jitter, 50.0))
        axes[0].set_ylabel("Time (ms)")
        axes[0].grid(True, alpha=0.3)
        axes[0].legend(loc="upper right")

        axes[1].plot(ticks, tput, label="Client Throughput (kbps)", color="#2ca02c", linewidth=1.8)
        if v_kbps:
            axes[1].plot(ticks, v_kbps, label="Client Video (kbps)", color="#38bdf8", linestyle="--", linewidth=1.3)
        if srv_ticks and srv_target_v:
            axes[1].plot(srv_ticks, srv_target_v, label="Server Target Video (kbps)", color="#f59e0b", linestyle=":")
        axes[1].set_ylim(0.0, padded_upper(tput + srv_target_v, 500.0))
        axes[1].set_ylabel("Bitrate (kbps)")
        axes[1].grid(True, alpha=0.3)
        axes[1].legend(loc="upper right")

        axes[2].plot(ticks, fps, label="Rendered FPS", color="#9467bd", linewidth=1.8)
        axes[2].plot(ticks, v_loss, label="Video Loss (%)", color="#d62728", linewidth=1.8)
        axes[2].set_ylim(0.0, padded_upper(fps + v_loss, 35.0))
        axes[2].set_xlabel("Time (s)")
        axes[2].set_ylabel("FPS / Loss %")
        axes[2].grid(True, alpha=0.3)
        axes[2].legend(loc="upper right")

        fig.tight_layout()
        fig.savefig(args.output_dir / f"timeline_{tag}.png", dpi=180)
        plt.close(fig)

    if not summary_rows:
        print("No valid telemetry rows found.")
        return

    summary_path = args.output_dir / "summary_metrics_table.csv"
    with summary_path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(summary_rows[0].keys()))
        writer.writeheader()
        writer.writerows(summary_rows)

    print(f"Generated {len(summary_rows)} charts and full 10-metric summary table at {summary_path}")


if __name__ == "__main__":
    main()
