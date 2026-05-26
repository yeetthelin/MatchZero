#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "order_book.h"

namespace matchzero {

class TradeLog {
public:
    void record(const Trade& trade);
    void flush_to_csv(const std::string& filename) const;
    std::vector<Trade> get_trades_since(uint64_t timestamp_ns) const;
    double vwap(uint64_t from_ns, uint64_t to_ns) const;

    const std::vector<Trade>& trades() const;

private:
    std::vector<Trade> trades_;
};

}  // namespace matchzero
