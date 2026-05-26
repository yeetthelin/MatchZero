#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace matchzero {

struct PriceLevel {
    double price{0.0};
    uint64_t total_quantity{0};
    int order_count{0};
};

struct BookSnapshot {
    uint64_t timestamp_ns{0};
    std::vector<PriceLevel> bids;
    std::vector<PriceLevel> asks;
    double best_bid{0.0};
    double best_ask{0.0};
    double spread{0.0};
    double mid{0.0};
};

class SnapshotLogger {
public:
    explicit SnapshotLogger(std::string filename, int interval_orders = 100);

    bool should_log(uint64_t order_count) const;
    void record(const BookSnapshot& snapshot);
    void flush_to_csv() const;

    const std::vector<BookSnapshot>& snapshots() const;

private:
    std::string filename_;
    int interval_orders_{100};
    std::vector<BookSnapshot> snapshots_;
};

}  // namespace matchzero
