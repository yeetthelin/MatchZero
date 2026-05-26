#include "src/order_book.h"
#include "src/strategy.h"
#include "src/trade_log.h"

#include <cstdint>
#include <iostream>
#include <random>

using namespace matchzero;

int main() {
    OrderBook book;
    TradeLog trade_log;
    MarketMaker market_maker(book, 10.0, 50);
    book.set_trade_callback([&](const Trade& trade) {
        trade_log.record(trade);
        market_maker.on_trade(trade);
    });

    std::mt19937_64 rng(99);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int> qty_dist(1, 100);
    double mid = 100.0;

    for (uint64_t i = 1; i <= 50'000; ++i) {
        if (coin(rng) < 0.5) {
            mid += (coin(rng) < 0.5 ? -0.01 : 0.01);
        }

        book.add_order(Side::BUY, mid - 0.02, 10, i * 2, 1000 + i, i);
        book.add_order(Side::SELL, mid + 0.02, 10, i * 2 + 1, 2000 + i, i);

        const auto snapshot = book.snapshot(5);
        market_maker.on_snapshot(snapshot);

        const Side other_side = side_dist(rng) == 0 ? Side::BUY : Side::SELL;
        book.add_market_order(other_side, qty_dist(rng), 1'000'000 + i, 50'000 + i, i);

        const auto trades = book.get_trades();
        for (const auto& trade : trades) {
            market_maker.on_trade(trade);
        }
    }

    market_maker.print_pnl();
    std::cout << "Recorded trades: " << trade_log.trades().size() << '\n';
    return 0;
}
