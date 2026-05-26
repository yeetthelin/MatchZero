#include "src/order_book.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace matchzero;

namespace {

struct OperationRecord {
    std::size_t index{0};
    std::string type;
    int64_t latency_ns{0};
};

template <typename T>
T percentile(std::vector<T> values, double pct) {
    if (values.empty()) {
        return T{};
    }
    const std::size_t rank = static_cast<std::size_t>(std::clamp(pct, 0.0, 1.0) * static_cast<double>(values.size() - 1));
    std::nth_element(values.begin(), values.begin() + rank, values.end());
    return values[rank];
}

}  // namespace

int main(int argc, char** argv) {
    std::size_t total_orders = 1'000'000;
    if (argc > 1) {
        total_orders = static_cast<std::size_t>(std::stoull(argv[1]));
    }
    OrderBook book;
    std::mt19937_64 rng(42);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::uniform_int_distribution<int> qty_dist(1, 100);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int> op_dist(0, 99);

    double mid = 100.0;
    uint64_t next_order_id = 1;
    std::vector<uint64_t> live_orders;
    live_orders.reserve(total_orders / 2);
    std::vector<int64_t> latencies;
    latencies.reserve(total_orders);
    std::vector<OperationRecord> records;
    records.reserve(total_orders);

    const auto start = std::chrono::high_resolution_clock::now();
    for (std::size_t i = 0; i < total_orders; ++i) {
        if (coin(rng) < 0.5) {
            mid += (coin(rng) < 0.5 ? -0.01 : 0.01);
        }

        const int op = op_dist(rng);
        const auto op_start = std::chrono::high_resolution_clock::now();
        std::string type;

        if (op < 60 || live_orders.empty()) {
            const Side side = side_dist(rng) == 0 ? Side::BUY : Side::SELL;
            const double price = mid + (side == Side::BUY ? -0.01 : 0.01) * static_cast<double>((i % 5) + 1);
            const uint64_t quantity = static_cast<uint64_t>(qty_dist(rng));
            const uint64_t order_id = next_order_id++;
            book.add_order(side, price, quantity, order_id, 1, i);
            live_orders.push_back(order_id);
            type = "limit_add";
        } else if (op < 80) {
            const std::size_t idx = static_cast<std::size_t>(rng() % live_orders.size());
            const uint64_t order_id = live_orders[idx];
            book.cancel_order(order_id);
            live_orders[idx] = live_orders.back();
            live_orders.pop_back();
            type = "cancel";
        } else if (op < 90) {
            const std::size_t idx = static_cast<std::size_t>(rng() % live_orders.size());
            const uint64_t order_id = live_orders[idx];
            const double price = mid + (coin(rng) < 0.5 ? -0.02 : 0.02);
            const uint64_t quantity = static_cast<uint64_t>(qty_dist(rng));
            book.modify_order(order_id, price, quantity, i);
            type = "modify";
        } else {
            const Side side = side_dist(rng) == 0 ? Side::BUY : Side::SELL;
            const uint64_t quantity = static_cast<uint64_t>(qty_dist(rng));
            const uint64_t order_id = next_order_id++;
            book.add_market_order(side, quantity, order_id, 1, i);
            type = "market";
        }

        const auto op_end = std::chrono::high_resolution_clock::now();
        const int64_t latency = std::chrono::duration_cast<std::chrono::nanoseconds>(op_end - op_start).count();
        latencies.push_back(latency);
        records.push_back(OperationRecord{i, std::move(type), latency});
    }
    const auto end = std::chrono::high_resolution_clock::now();

    const double elapsed_seconds = std::chrono::duration_cast<std::chrono::duration<double>>(end - start).count();
    const double throughput = static_cast<double>(total_orders) / elapsed_seconds;
    const auto minmax = std::minmax_element(latencies.begin(), latencies.end());
    const int64_t p50 = percentile(latencies, 0.50);
    const int64_t p95 = percentile(latencies, 0.95);
    const int64_t p99 = percentile(latencies, 0.99);
    const int64_t p999 = percentile(latencies, 0.999);

    std::ofstream csv("bench_results.csv", std::ios::trunc);
    csv << "operation_index,operation_type,latency_ns\n";
    for (const auto& record : records) {
        csv << record.index << ',' << record.type << ',' << record.latency_ns << '\n';
    }

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Total orders processed: " << total_orders << '\n';
    std::cout << "Throughput (orders/sec): " << throughput << '\n';
    std::cout << "Latency p50 (ns): " << p50 << '\n';
    std::cout << "Latency p95 (ns): " << p95 << '\n';
    std::cout << "Latency p99 (ns): " << p99 << '\n';
    std::cout << "Latency p99.9 (ns): " << p999 << '\n';
    std::cout << "Min latency (ns): " << *minmax.first << '\n';
    std::cout << "Max latency (ns): " << *minmax.second << '\n';
    std::cout << "Total trades generated: " << book.get_trades().size() << '\n';

    return 0;
}
