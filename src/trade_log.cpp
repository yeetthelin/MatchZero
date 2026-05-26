#include "trade_log.h"

#include <fstream>

namespace matchzero {

void TradeLog::record(const Trade& trade) {
    trades_.push_back(trade);
}

void TradeLog::flush_to_csv(const std::string& filename) const {
    std::ofstream file(filename, std::ios::trunc);
    file << "trade_id,buy_order_id,sell_order_id,price,quantity,timestamp_ns\n";
    for (const auto& trade : trades_) {
        file << trade.trade_id << ','
             << trade.buy_order_id << ','
             << trade.sell_order_id << ','
             << trade.price << ','
             << trade.quantity << ','
             << trade.timestamp_ns << '\n';
    }
}

std::vector<Trade> TradeLog::get_trades_since(uint64_t timestamp_ns) const {
    std::vector<Trade> result;
    for (const auto& trade : trades_) {
        if (trade.timestamp_ns >= timestamp_ns) {
            result.push_back(trade);
        }
    }
    return result;
}

double TradeLog::vwap(uint64_t from_ns, uint64_t to_ns) const {
    long double notional = 0.0L;
    uint64_t total_quantity = 0;
    for (const auto& trade : trades_) {
        if (trade.timestamp_ns < from_ns || trade.timestamp_ns > to_ns) {
            continue;
        }
        notional += static_cast<long double>(trade.price) * static_cast<long double>(trade.quantity);
        total_quantity += trade.quantity;
    }
    if (total_quantity == 0) {
        return 0.0;
    }
    return static_cast<double>(notional / static_cast<long double>(total_quantity));
}

const std::vector<Trade>& TradeLog::trades() const {
    return trades_; 
}

}  // namespace matchzero
