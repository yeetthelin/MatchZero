#pragma once

#include <cstdint>

#include "order_book.h"

namespace matchzero {

class MarketMaker {
public:
    MarketMaker(OrderBook& book, double spread_bps, uint64_t max_inventory);

    void on_snapshot(const BookSnapshot& snapshot);
    void on_trade(const Trade& trade);
    void print_pnl() const;

private:
    void cancel_quotes();
    void place_quotes(double mid);

    OrderBook& book_;
    double spread_bps_{0.0};
    uint64_t max_inventory_{0};
    uint64_t bid_order_id_{0};
    uint64_t ask_order_id_{0};
    uint64_t next_order_id_{1'000'000};
    int64_t inventory_{0};
    double realized_pnl_{0.0};
    uint64_t total_fills_{0};
    double notional_filled_{0.0};
};

}  // namespace matchzero
