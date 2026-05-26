MatchZero is a high-performance in-memory limit order book (LOB) engine implemented in C++ with a Python backtesting and observability layer (pybind11 + Streamlit).

Status
------
- Demo/research-ready: core matching engine, Python bindings, backtester, benchmark harness, trade logging, snapshotting, and a Streamlit dashboard are implemented.
- Profiling-driven optimization applied: container reservation reduced allocator churn. Measured improvement: p99.9 latency reduced from ~4.8 µs → ~2.08 µs and throughput increased from ~4.7M → ~5.48M orders/sec (1M synthetic workload on macOS/clang).

Quick start (macOS / Python 3.12)
--------------------------------
1. Build the C++ library and Python extension (pybind11):

```bash
mkdir -p build && cd build
cmake ..
cmake --build . --target all

# or quick build for Python extension (macOS):
clang++ -O3 -Wall -shared -std=c++17 -fPIC $(python3 -m pybind11 --includes) \
  src/bindings.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp \
  -undefined dynamic_lookup -o matchzero$(python3-config --extension-suffix)
```

2. Install Python dependencies:

```bash
python3 -m pip install --user -r python/requirements.txt
```

3. Run the Python backtest:

```bash
PYTHONPATH=. python3 python/backtest.py
```

4. Start the Streamlit dashboard:

```bash
PYTHONPATH=. python3 -m streamlit run python/streamlit_app.py
```

Benchmarks & profiling
----------------------
- Synthetic benchmark: `bench.cpp` produces throughput and latency percentiles. Example run (1,000,000 orders):

```bash
clang++ -O2 -std=c++17 bench.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp -o /tmp/mz_bench
/tmp/mz_bench 1000000
```

- Profiling on macOS (sample):

```bash
# run a long bench in background, then capture samples
sample <pid> 6 1 -fullPaths -file /tmp/mz_sample.txt
```

Engineering notes
-----------------
- Data structures: price ladder implemented with `std::map<double, std::deque<Order>>` and an `std::unordered_map` index for O(1) order-id lookups. Optimizations focused on reducing container rehash/growth overhead.
- Trade emission: lock-free-ish ring buffer and optional Python callback (GIL acquired when invoking Python).
- Current limits: single-threaded ingest; multi-threaded redesign (per-core queues, lock-free structures) is listed as a clear next step for production-scale throughput.

Next steps / suggestions
------------------------
- Package release artifacts (CMake targets, wheels) for easy distribution.
- Implement multi-threaded ingestion and scale tests for multi-core performance.
- Add WebSocket live feed to the dashboard and expand test coverage.

Contributing
------------
Contributions welcome — open issues and PRs. See `python/` and `src/` for examples and tests.

License
-------
MIT (add LICENSE file if you want explicit license text).


Quick start

- Build the Python extension (macOS example):

```bash
python3 -m pip install --user pybind11
clang++ -O3 -Wall -shared -std=c++17 -fPIC $(python3 -m pybind11 --includes) \
  src/bindings.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp \
  -undefined dynamic_lookup -o matchzero$(python3-config --extension-suffix)
```

- Install Python requirements and run the Streamlit dashboard:

```bash
# from project root
python3 -m pip install -r python/requirements.txt
PYTHONPATH=. python3 -m streamlit run python/streamlit_app.py
```

- Run the example backtest/demo (uses the built `matchzero` extension):

```bash
PYTHONPATH=. python3 python/backtest.py
# or run demos in C++: ./mm_driver && ./driver
```

Troubleshooting

- "Could not find a version that satisfies the requirement matchzero": `matchzero` is a local C++ extension, not a PyPI package. Build the extension (see Quick start) and run with `PYTHONPATH=.` so Python finds the .so file.
- `streamlit` not found on PATH: either run via `python -m streamlit` or add `~/Library/Python/3.12/bin` (or your pip user bin) to your PATH.
- Streamlit reload/experimental APIs: older/newer Streamlit versions change APIs like `experimental_rerun`. The dashboard uses query-param persistence and a small client reload script — if you see "Please reload the page to refresh.", do a manual browser reload once.
- macOS linking: on macOS we use `-undefined dynamic_lookup` to allow Python to resolve the C API at runtime. If you see linker errors, ensure your Python dev headers and `pybind11` are installed and you're using the same Python interpreter as in `python3`.

Files

- `trades.csv`: trade log emitted by drivers/backtests.
- `snapshots.csv` (optional): book depth snapshots; if present the dashboard shows a depth heatmap.
- `src/`: C++ engine and utilities.
- `python/streamlit_app.py`: minimal observability UI.

Next steps

- Add CMake + CI to simplify building on multiple platforms.
- Improve dashboard visuals and add live WebSocket integration for real-time feeds.