#include "src/order_book.h"
#include "src/trade_log.h"

#include <cstdint>
#include <iostream>
#include <random>

using namespace matchzero;

int main() {
    OrderBook book;
    TradeLog trade_log;
    book.set_trade_callback([&trade_log](const Trade& trade) { trade_log.record(trade); });

    std::mt19937_64 rng(7);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int> qty_dist(1, 100);
    double mid = 100.0;

    for (uint64_t i = 1; i <= 1000; ++i) {
        if (coin(rng) < 0.5) {
            mid += (coin(rng) < 0.5 ? -0.01 : 0.01);
        }

        const int op = static_cast<int>(rng() % 100);
        if (op < 65) {
            const Side side = side_dist(rng) == 0 ? Side::BUY : Side::SELL;
            const double price = mid + (side == Side::BUY ? -0.02 : 0.02);
            book.add_order(side, price, qty_dist(rng), i, 100 + i, i);
        } else if (op < 85) {
            book.cancel_order(i / 2);
        } else if (op < 95) {
            book.modify_order(i / 3, mid, qty_dist(rng), i);
        } else {
            const Side side = side_dist(rng) == 0 ? Side::BUY : Side::SELL;
            book.add_market_order(side, qty_dist(rng), i, 200 + i, i);
        }

        (void)book.get_trades();
    }

    trade_log.flush_to_csv("trades.csv");
    std::cout << "Trades written: " << trade_log.trades().size() << '\n';
    std::cout << "VWAP: " << trade_log.vwap(0, 1'000) << '\n';
    return 0;
}
