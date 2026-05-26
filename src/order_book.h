#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "snapshot.h"

namespace matchzero {

enum class Side {
    BUY,
    SELL,
};

enum class OrderType {
    LIMIT,
    MARKET,
};

struct Order {
    uint64_t order_id{0};
    Side side{Side::BUY};
    double price{0.0};
    uint64_t quantity{0};
    uint64_t timestamp_ns{0};
    uint64_t trader_id{0};
};

struct Trade {
    uint64_t trade_id{0};
    uint64_t buy_order_id{0};
    uint64_t sell_order_id{0};
    double price{0.0};
    uint64_t quantity{0};
    uint64_t timestamp_ns{0};
};

struct BookLevel {
    double price{0.0};
    uint64_t quantity{0};
};

struct DepthSnapshot {
    std::vector<BookLevel> bids;
    std::vector<BookLevel> asks;
};

class OrderBook {
public:
    explicit OrderBook(std::size_t trade_buffer_capacity = 1u << 20);

    void set_trade_callback(std::function<void(const Trade&)> callback);

    bool add_order(Side side,
                   double price,
                   uint64_t quantity,
                   uint64_t order_id,
                   uint64_t trader_id = 0,
                   uint64_t timestamp_ns = 0);

    bool add_market_order(Side side,
                          uint64_t quantity,
                          uint64_t order_id,
                          uint64_t trader_id = 0,
                          uint64_t timestamp_ns = 0);

    bool cancel_order(uint64_t order_id);

    bool modify_order(uint64_t order_id,
                      double new_price,
                      uint64_t new_quantity,
                      uint64_t timestamp_ns = 0);

    double get_best_bid() const;
    double get_best_ask() const;

    DepthSnapshot get_depth(std::size_t levels = 10) const;
    BookSnapshot snapshot(int depth = 10) const;

    std::vector<Trade> get_trades();

    std::size_t resting_order_count() const;

private:
    struct OrderLocation {
        Side side{Side::BUY};
        double price{0.0};
    };

    class TradeBuffer {
    public:
        explicit TradeBuffer(std::size_t capacity);

        bool push(const Trade& trade);
        std::vector<Trade> drain();

    private:
        std::vector<Trade> buffer_;
        std::atomic<std::size_t> write_index_{0};
        std::atomic<std::size_t> read_index_{0};
    };

    using PriceLevelMap = std::map<double, std::deque<Order>>;

    bool crosses_book(Side side, double price) const;
    bool match_order(Order incoming, bool is_market_order);
    void add_to_book(const Order& order);
    void erase_order_from_level(Side side, double price, uint64_t order_id);
    void remove_price_level_if_empty(Side side, double price);
    std::optional<Order> find_order(uint64_t order_id) const;
    uint64_t next_trade_id();
    double get_best_price(const PriceLevelMap& book, bool is_bid_side) const;

    PriceLevelMap bids_;
    PriceLevelMap asks_;
    std::unordered_map<uint64_t, Order> order_index_;
    std::unordered_map<uint64_t, OrderLocation> order_locations_;
    TradeBuffer trade_buffer_;
    std::function<void(const Trade&)> trade_callback_;
    std::atomic<uint64_t> trade_id_counter_{1};
};

}  // namespace matchzero
