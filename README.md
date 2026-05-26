# MatchZero - Limit Order Book Engine

## Architecture

```text
Order Stream -> Matching Engine -> Trade Log + Snapshot Logger -> Market Making Strategy
```

## Components

- `src/order_book.h` / `src/order_book.cpp`: core price-time-priority matching engine.
- `src/snapshot.h` / `src/snapshot.cpp`: book snapshot model and CSV snapshot logger.
- `src/trade_log.h` / `src/trade_log.cpp`: trade persistence, VWAP, and CSV output.
- `src/strategy.h` / `src/mm_strategy.cpp`: naive market maker strategy on top of snapshots and trades.
- `bench.cpp`: synthetic latency benchmark and CSV latency dump.
- `driver.cpp`: 1000-order trade log demo and VWAP report.
- `mm_driver.cpp`: market maker simulation and PnL summary.

## Build & Run

```bash
clang++ -std=c++17 -O2 -Wall bench.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp -o bench
clang++ -std=c++17 -O2 -Wall driver.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp -o driver
clang++ -std=c++17 -O2 -Wall mm_driver.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp src/mm_strategy.cpp -o mm_driver
```

### Python bindings (pybind11)

Install pybind11 headers first (recommended via pip):

```bash
python3 -m pip install --user pybind11
```

Build the Python extension (Linux/macOS example):

```bash
clang++ -O3 -Wall -shared -std=c++17 -fPIC $(python3 -m pybind11 --includes) \
	src/bindings.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp \
	-o matchzero$(python3-config --extension-suffix)
```

Then in Python:

```python
import matchzero
book = matchzero.OrderBook()
book.add_order(matchzero.Side.BUY, 100.0, 10, 1)
print(book.get_best_bid(), book.get_best_ask())
```


## Benchmark Results

| Metric | Value |
| --- | --- |
| Throughput | TBD |
| p50 latency | TBD |
| p95 latency | TBD |
| p99 latency | TBD |
| p99.9 latency | TBD |

## Design Decisions

- `std::map` is used for price levels because it keeps prices ordered and supports `O(log n)` insertion and deletion.
- `std::deque` is used for FIFO queues at each price because it preserves insertion order and supports efficient pop-front behavior.
- `std::unordered_map` is used for order lookup because cancel and modify operations need average `O(1)` access by order ID.
- Compared with a sorted array, this avoids expensive re-sorting on every insert. Compared with a skip list, it stays in the standard library and keeps the implementation simpler. Compared with `flat_hash_map`, it retains standard portability.

## Future Work

- Lock-free queue for trade output with `moodycamel::ConcurrentQueue`.
- Python bindings via `pybind11` for strategy backtesting.
- LOBSTER format ingestion for real market replay.
- Separate threads for order intake, matching, and snapshot logging.
- FPGA offload considerations for sub-microsecond matching.
