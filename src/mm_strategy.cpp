#include "strategy.h"

#include <cmath>
#include <iostream>

namespace matchzero {

MarketMaker::MarketMaker(OrderBook& book, double spread_bps, uint64_t max_inventory)
    : book_(book), spread_bps_(spread_bps), max_inventory_(max_inventory) {}

void MarketMaker::cancel_quotes() {
    if (bid_order_id_ != 0) {
        book_.cancel_order(bid_order_id_);
        bid_order_id_ = 0;
    }
    if (ask_order_id_ != 0) {
        book_.cancel_order(ask_order_id_);
        ask_order_id_ = 0;
    }
}

void MarketMaker::place_quotes(double mid) {
    const double half_spread = mid * (spread_bps_ / 10'000.0) * 0.5;
    double bid_price = mid - half_spread;
    double ask_price = mid + half_spread;

    if (inventory_ > static_cast<int64_t>(max_inventory_)) {
        bid_price -= half_spread;
        ask_price += half_spread;
    } else if (inventory_ < -static_cast<int64_t>(max_inventory_)) {
        bid_price += half_spread;
        ask_price -= half_spread;
    }

    bid_order_id_ = next_order_id_++;
    ask_order_id_ = next_order_id_++;

    book_.add_order(Side::BUY, bid_price, 1, bid_order_id_, 999, 0);
    book_.add_order(Side::SELL, ask_price, 1, ask_order_id_, 999, 0);
}

void MarketMaker::on_snapshot(const BookSnapshot& snapshot) {
    cancel_quotes();
    if (snapshot.mid > 0.0) {
        place_quotes(snapshot.mid);
    }
}

void MarketMaker::on_trade(const Trade& trade) {
    if (trade.buy_order_id == bid_order_id_) {
        inventory_ += static_cast<int64_t>(trade.quantity);
        realized_pnl_ -= trade.price * static_cast<double>(trade.quantity);
        total_fills_ += trade.quantity;
        notional_filled_ += trade.price * static_cast<double>(trade.quantity);
    }
    if (trade.sell_order_id == ask_order_id_) {
        inventory_ -= static_cast<int64_t>(trade.quantity);
        realized_pnl_ += trade.price * static_cast<double>(trade.quantity);
        total_fills_ += trade.quantity;
        notional_filled_ += trade.price * static_cast<double>(trade.quantity);
    }
}

void MarketMaker::print_pnl() const {
    const double avg_fill_price = total_fills_ == 0 ? 0.0 : notional_filled_ / static_cast<double>(total_fills_);
    std::cout << "MarketMaker summary\n";
    std::cout << "  total fills: " << total_fills_ << '\n';
    std::cout << "  final inventory: " << inventory_ << '\n';
    std::cout << "  realized PnL: " << realized_pnl_ << '\n';
    std::cout << "  avg fill price: " << avg_fill_price << '\n';
}

}  // namespace matchzero
