#!/usr/bin/env python3
"""Generates publication-ready ACN1 report charts from exported Server & Client CSV logs.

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

    summary_rows: list[dict[str, str | float]] = []

    for csv_path in client_files:
        rows = load_csv(csv_path)
        if not rows:
            continue
        tag = csv_path.stem.removeprefix("client_")
        ticks = col_float(rows, "tick_s")
        e2e = col_float(rows, "e2e_latency_ms")
        jitter = col_float(rows, "video_jitter_ms")
        occ = col_float(rows, "buf_occ_ms")
        tput = col_float(rows, "throughput_kbps")
        fps = col_float(rows, "rendered_fps")
        loss = col_float(rows, "video_loss_pct")
        cpu = col_float(rows, "client_cpu_pct")
        underflows = col_float(rows, "buf_underflows")

        summary_rows.append(
            {
                "scenario": tag,
                "avg_e2e_ms": round(mean(e2e), 2) if e2e else 0.0,
                "avg_loss_pct": round(mean(loss), 3) if loss else 0.0,
                "avg_jitter_ms": round(mean(jitter), 2) if jitter else 0.0,
                "avg_tput_kbps": round(mean(tput), 1) if tput else 0.0,
                "avg_buf_occ_ms": round(mean(occ), 2) if occ else 0.0,
                "total_underflows": int(underflows[-1]) if underflows else 0,
                "avg_fps": round(mean(fps), 2) if fps else 0.0,
                "avg_cpu_pct": round(mean(cpu), 2) if cpu else 0.0,
            }
        )

        fig, axes = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
        fig.suptitle(f"ACN1 Telemetry Timeline - {tag}", fontsize=13, fontweight="bold")

        axes[0].plot(ticks, e2e, label="E2E Latency (ms)", color="#1f77b4")
        axes[0].plot(ticks, occ, label="Buffer Occupancy (ms)", color="#17becf")
        axes[0].plot(ticks, jitter, label="Interarrival Jitter (ms)", color="#ff7f0e")
        axes[0].set_ylabel("Time (ms)")
        axes[0].grid(True, alpha=0.3)
        axes[0].legend(loc="upper right")

        axes[1].plot(ticks, tput, label="Throughput (kbps)", color="#2ca02c")
        axes[1].set_ylabel("Throughput (kbps)")
        axes[1].grid(True, alpha=0.3)
        axes[1].legend(loc="upper right")

        axes[2].plot(ticks, fps, label="Rendered FPS", color="#9467bd")
        axes[2].plot(ticks, loss, label="Packet Loss (%)", color="#d62728")
        axes[2].set_xlabel("Time (s)")
        axes[2].set_ylabel("FPS / Loss %")
        axes[2].grid(True, alpha=0.3)
        axes[2].legend(loc="upper right")

        fig.tight_layout()
        fig.savefig(args.output_dir / f"timeline_{tag}.png", dpi=180)
        plt.close(fig)

    summary_path = args.output_dir / "summary_metrics_table.csv"
    with summary_path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(summary_rows[0].keys()))
        writer.writeheader()
        writer.writerows(summary_rows)

    print(f"Generated {len(summary_rows)} charts and summary table at {summary_path}")


if __name__ == "__main__":
    main()
