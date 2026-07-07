#!/usr/bin/env python3
"""Continuously generate trades and append them to trades.csv for dashboard live updates."""

from __future__ import annotations

import argparse
import csv
import random
import time
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]

def _read_max_trade_id(csv_path: Path) -> int:
    if not csv_path.exists():
        return 0

    max_id = 0
    with csv_path.open("r", newline="") as fh:
        reader = csv.DictReader(fh)
        for row in reader:
            try:
                trade_id = int(row.get("trade_id", "0") or 0)
            except ValueError:
                continue
            if trade_id > max_id:
                max_id = trade_id
    return max_id


def _reset_csv(csv_path: Path) -> None:
    fieldnames = ["trade_id", "buy_order_id", "sell_order_id", "price", "quantity", "timestamp_ns"]
    with csv_path.open("w", newline="") as fh:
        writer = csv.DictWriter(fh, fieldnames=fieldnames)
        writer.writeheader()


def _dedupe_csv_keep_first(csv_path: Path) -> tuple[int, int]:
    if not csv_path.exists():
        return 0, 0

    with csv_path.open("r", newline="") as fh:
        reader = csv.DictReader(fh)
        rows = list(reader)
        fieldnames = reader.fieldnames or [
            "trade_id",
            "buy_order_id",
            "sell_order_id",
            "price",
            "quantity",
            "timestamp_ns",
        ]

    seen: set[str] = set()
    deduped: list[dict[str, str]] = []
    removed = 0
    for row in rows:
        trade_id = str(row.get("trade_id", ""))
        if trade_id in seen:
            removed += 1
            continue
        seen.add(trade_id)
        deduped.append(row)

    if removed > 0:
        with csv_path.open("w", newline="") as fh:
            writer = csv.DictWriter(fh, fieldnames=fieldnames)
            writer.writeheader()
            writer.writerows(deduped)

    return len(rows), removed


def _ensure_writer(csv_path: Path) -> tuple[csv.DictWriter, object]:
    new_file = not csv_path.exists() or csv_path.stat().st_size == 0
    fh = csv_path.open("a", newline="")
    fieldnames = ["trade_id", "buy_order_id", "sell_order_id", "price", "quantity", "timestamp_ns"]
    writer = csv.DictWriter(fh, fieldnames=fieldnames)
    if new_file:
        writer.writeheader()
        fh.flush()
    return writer, fh


def _seed_liquidity(book, matchzero_module, next_order_id: int, mid: float) -> int:
    ts = time.time_ns()
    for i in range(10):
        bid_px = mid - 0.03 - 0.01 * i
        ask_px = mid + 0.03 + 0.01 * i
        book.add_order(matchzero_module.Side.BUY, bid_px, random.randint(5, 25), next_order_id, 10_000 + i, ts)
        next_order_id += 1
        book.add_order(matchzero_module.Side.SELL, ask_px, random.randint(5, 25), next_order_id, 20_000 + i, ts)
        next_order_id += 1
    _ = book.get_trades()
    return next_order_id


def run_live_feed(
    output_csv: Path,
    interval_sec: float,
    market_order_prob: float,
    dedupe_on_start: bool,
    max_ticks: int,
    dedupe_only: bool,
    reset_output: bool,
) -> None:
    if reset_output:
        _reset_csv(output_csv)

    if dedupe_on_start:
        before, removed = _dedupe_csv_keep_first(output_csv)
        if removed > 0:
            print(f"Deduped {removed} duplicate rows from {before} rows in {output_csv}")

    if dedupe_only:
        print("Dedupe-only mode complete.")
        return

    import matchzero

    starting_trade_id = _read_max_trade_id(output_csv)

    writer, fh = _ensure_writer(output_csv)
    book = matchzero.OrderBook()

    next_order_id = 1_000_000
    mid = 100.0
    next_order_id = _seed_liquidity(book, matchzero, next_order_id, mid)

    ticks = 0
    appended = 0
    print(f"Live feed started. Writing to {output_csv}. Press Ctrl+C to stop.")
    try:
        while True:
            ticks += 1
            mid += random.choice([-0.01, 0.0, 0.01])
            now_ns = time.time_ns()

            # Keep both sides populated around mid.
            book.add_order(
                matchzero.Side.BUY,
                mid - random.uniform(0.01, 0.05),
                random.randint(1, 20),
                next_order_id,
                111,
                now_ns,
            )
            next_order_id += 1
            book.add_order(
                matchzero.Side.SELL,
                mid + random.uniform(0.01, 0.05),
                random.randint(1, 20),
                next_order_id,
                222,
                now_ns,
            )
            next_order_id += 1

            if random.random() < market_order_prob:
                side = matchzero.Side.BUY if random.random() < 0.5 else matchzero.Side.SELL
                book.add_market_order(side, random.randint(1, 10), next_order_id, 333, now_ns)
                next_order_id += 1

            trades = book.get_trades()
            for trade in trades:
                # Keep ids monotonic in CSV even if file already had previous sessions.
                trade_id = int(trade["trade_id"])
                csv_trade_id = starting_trade_id + trade_id
                writer.writerow(
                    {
                        "trade_id": csv_trade_id,
                        "buy_order_id": int(trade["buy_order_id"]),
                        "sell_order_id": int(trade["sell_order_id"]),
                        "price": float(trade["price"]),
                        "quantity": int(trade["quantity"]),
                        "timestamp_ns": int(trade["timestamp_ns"]),
                    }
                )
                appended += 1

            fh.flush()

            if ticks % 10 == 0:
                print(f"ticks={ticks} appended_trades={appended}")

            if max_ticks > 0 and ticks >= max_ticks:
                break

            time.sleep(interval_sec)
    except KeyboardInterrupt:
        pass
    finally:
        fh.close()

    print(f"Stopped. Total appended trades: {appended}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Append live trades to trades.csv for Streamlit dashboard")
    parser.add_argument("--output", type=Path, default=PROJECT_ROOT / "trades.csv", help="CSV output path")
    parser.add_argument("--interval", type=float, default=0.5, help="Loop interval in seconds")
    parser.add_argument("--market-order-prob", type=float, default=0.65, help="Probability of market order per tick")
    parser.add_argument("--dedupe-on-start", action="store_true", help="Deduplicate existing CSV by trade_id before appending")
    parser.add_argument("--dedupe-only", action="store_true", help="Only deduplicate existing CSV and exit")
    parser.add_argument("--reset-output", action="store_true", help="Truncate CSV and start from a fresh file on launch")
    parser.add_argument("--ticks", type=int, default=0, help="Max ticks to run (0 means infinite)")
    args = parser.parse_args()

    run_live_feed(
        output_csv=args.output,
        interval_sec=max(args.interval, 0.05),
        market_order_prob=min(max(args.market_order_prob, 0.0), 1.0),
        dedupe_on_start=args.dedupe_on_start,
        max_ticks=max(args.ticks, 0),
        dedupe_only=args.dedupe_only,
        reset_output=args.reset_output,
    )
