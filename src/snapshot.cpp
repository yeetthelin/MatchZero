#include "snapshot.h"

#include <fstream>
#include <sstream>
#include <utility>

namespace matchzero {

SnapshotLogger::SnapshotLogger(std::string filename, int interval_orders)
    : filename_(std::move(filename)), interval_orders_(interval_orders > 0 ? interval_orders : 1) {}

bool SnapshotLogger::should_log(uint64_t order_count) const {
    return interval_orders_ > 0 && (order_count % static_cast<uint64_t>(interval_orders_) == 0);
}

void SnapshotLogger::record(const BookSnapshot& snapshot) {
    snapshots_.push_back(snapshot);
}

void SnapshotLogger::flush_to_csv() const {
    std::ofstream file(filename_, std::ios::trunc);
    file << "timestamp_ns,best_bid,best_ask,spread,mid,bid_depth_1,bid_depth_2,bid_depth_3,bid_depth_4,bid_depth_5,ask_depth_1,ask_depth_2,ask_depth_3,ask_depth_4,ask_depth_5\n";
    for (const auto& snapshot : snapshots_) {
        file << snapshot.timestamp_ns << ','
             << snapshot.best_bid << ','
             << snapshot.best_ask << ','
             << snapshot.spread << ','
             << snapshot.mid;
        for (int i = 0; i < 5; ++i) {
            file << ',' << (i < static_cast<int>(snapshot.bids.size()) ? snapshot.bids[i].total_quantity : 0);
        }
        for (int i = 0; i < 5; ++i) {
            file << ',' << (i < static_cast<int>(snapshot.asks.size()) ? snapshot.asks[i].total_quantity : 0);
        }
        file << '\n';
    }
}

const std::vector<BookSnapshot>& SnapshotLogger::snapshots() const {
    return snapshots_;
}

}  // namespace matchzero
