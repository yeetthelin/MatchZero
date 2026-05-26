#include "order_book.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "snapshot.h"

namespace matchzero {

namespace {

constexpr double kNoPrice = std::numeric_limits<double>::quiet_NaN();

}  // namespace

OrderBook::TradeBuffer::TradeBuffer(std::size_t capacity)
    : buffer_(std::max<std::size_t>(capacity, 1)) {}

bool OrderBook::TradeBuffer::push(const Trade& trade) {
    const std::size_t current_write = write_index_.load(std::memory_order_relaxed);
    const std::size_t current_read = read_index_.load(std::memory_order_acquire);
    if (current_write - current_read >= buffer_.size()) {
        return false;
    }

    buffer_[current_write % buffer_.size()] = trade;
    write_index_.store(current_write + 1, std::memory_order_release);
    return true;
}

std::vector<Trade> OrderBook::TradeBuffer::drain() {
    std::vector<Trade> trades;
    const std::size_t current_read = read_index_.load(std::memory_order_relaxed);
    const std::size_t current_write = write_index_.load(std::memory_order_acquire);
    trades.reserve(current_write - current_read);

    std::size_t read_cursor = current_read;
    while (read_cursor < current_write) {
        trades.push_back(buffer_[read_cursor % buffer_.size()]);
        ++read_cursor;
    }

    read_index_.store(current_write, std::memory_order_release);
    return trades;
}

OrderBook::OrderBook(std::size_t trade_buffer_capacity)
    : trade_buffer_(trade_buffer_capacity) {
    order_index_.reserve(1 << 20);
    order_locations_.reserve(1 << 20);
}

void OrderBook::set_trade_callback(std::function<void(const Trade&)> callback) {
    trade_callback_ = std::move(callback);
}

bool OrderBook::crosses_book(Side side, double price) const {
    if (side == Side::BUY) {
        const double best_ask = get_best_ask();
        return !std::isnan(best_ask) && price >= best_ask;
    }

    const double best_bid = get_best_bid();
    return !std::isnan(best_bid) && price <= best_bid;
}

double OrderBook::get_best_price(const PriceLevelMap& book, bool is_bid_side) const {
    if (book.empty()) {
        return kNoPrice;
    }

    if (is_bid_side) {
        return book.rbegin()->first;
    }

    return book.begin()->first;
}

double OrderBook::get_best_bid() const {
    return get_best_price(bids_, true);
}

double OrderBook::get_best_ask() const {
    return get_best_price(asks_, false);
}

uint64_t OrderBook::next_trade_id() {
    return trade_id_counter_.fetch_add(1, std::memory_order_relaxed);
}

bool OrderBook::add_order(Side side,
                          double price,
                          uint64_t quantity,
                          uint64_t order_id,
                          uint64_t trader_id,
                          uint64_t timestamp_ns) {
    if (quantity == 0 || order_id == 0) {
        return false;
    }

    if (order_index_.find(order_id) != order_index_.end()) {
        return false;
    }

    Order order{order_id, side, price, quantity, timestamp_ns, trader_id};
    if (match_order(order, false)) {
        return true;
    }

    if (order.quantity > 0) {
        add_to_book(order);
    }

    return true;
}

bool OrderBook::add_market_order(Side side,
                                 uint64_t quantity,
                                 uint64_t order_id,
                                 uint64_t trader_id,
                                 uint64_t timestamp_ns) {
    if (quantity == 0 || order_id == 0) {
        return false;
    }

    if (order_index_.find(order_id) != order_index_.end()) {
        return false;
    }

    Order order{order_id, side, 0.0, quantity, timestamp_ns, trader_id};
    match_order(order, true);
    return true;
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto location_it = order_locations_.find(order_id);
    if (location_it == order_locations_.end()) {
        return false;
    }

    const OrderLocation location = location_it->second;
    auto& book = (location.side == Side::BUY) ? bids_ : asks_;
    auto level_it = book.find(location.price);
    if (level_it == book.end()) {
        return false;
    }

    auto& level = level_it->second;
    const auto order_it = std::find_if(level.begin(), level.end(), [order_id](const Order& order) {
        return order.order_id == order_id;
    });

    if (order_it == level.end()) {
        return false;
    }

    level.erase(order_it);
    order_index_.erase(order_id);
    order_locations_.erase(location_it);
    remove_price_level_if_empty(location.side, location.price);
    return true;
}

bool OrderBook::modify_order(uint64_t order_id,
                             double new_price,
                             uint64_t new_quantity,
                             uint64_t timestamp_ns) {
    auto existing = find_order(order_id);
    if (!existing.has_value()) {
        return false;
    }

    const uint64_t trader_id = existing->trader_id;
    const Side side = existing->side;

    if (!cancel_order(order_id)) {
        return false;
    }

    return add_order(side, new_price, new_quantity, order_id, trader_id, timestamp_ns);
}

bool OrderBook::match_order(Order incoming, bool is_market_order) {
    auto& opposite_book = (incoming.side == Side::BUY) ? asks_ : bids_;
    while (incoming.quantity > 0 && !opposite_book.empty()) {
        auto level_it = (incoming.side == Side::BUY) ? opposite_book.begin() : std::prev(opposite_book.end());
        const double best_price = level_it->first;

        if (!is_market_order) {
            const bool crosses = (incoming.side == Side::BUY)
                                     ? (incoming.price >= best_price)
                                     : (incoming.price <= best_price);
            if (!crosses) {
                break;
            }
        }

        auto& resting_queue = level_it->second;
        if (resting_queue.empty()) {
            opposite_book.erase(level_it);
            continue;
        }

        Order& resting = resting_queue.front();
        const uint64_t matched_quantity = std::min(incoming.quantity, resting.quantity);
        incoming.quantity -= matched_quantity;
        resting.quantity -= matched_quantity;

        Trade trade{
            next_trade_id(),
            incoming.side == Side::BUY ? incoming.order_id : resting.order_id,
            incoming.side == Side::SELL ? incoming.order_id : resting.order_id,
            best_price,
            matched_quantity,
            incoming.timestamp_ns != 0 ? incoming.timestamp_ns : resting.timestamp_ns,
        };
        trade_buffer_.push(trade);
        if (trade_callback_) {
            trade_callback_(trade);
        }

        if (resting.quantity == 0) {
            order_index_.erase(resting.order_id);
            order_locations_.erase(resting.order_id);
            resting_queue.pop_front();
        } else {
            order_index_[resting.order_id] = resting;
        }

        if (resting_queue.empty()) {
            opposite_book.erase(level_it);
        }
    }

    if (!is_market_order && incoming.quantity > 0) {
        add_to_book(incoming);
    }

    return true;
}

void OrderBook::add_to_book(const Order& order) {
    auto& book = (order.side == Side::BUY) ? bids_ : asks_;
    auto& level = book[order.price];
    level.push_back(order);
    order_index_[order.order_id] = order;
    order_locations_[order.order_id] = OrderLocation{order.side, order.price};
}

void OrderBook::erase_order_from_level(Side side, double price, uint64_t order_id) {
    auto& book = (side == Side::BUY) ? bids_ : asks_;
    auto level_it = book.find(price);
    if (level_it == book.end()) {
        return;
    }

    auto& level = level_it->second;
    const auto order_it = std::find_if(level.begin(), level.end(), [order_id](const Order& order) {
        return order.order_id == order_id;
    });
    if (order_it != level.end()) {
        level.erase(order_it);
        order_index_.erase(order_id);
        order_locations_.erase(order_id);
    }
}

void OrderBook::remove_price_level_if_empty(Side side, double price) {
    auto& book = (side == Side::BUY) ? bids_ : asks_;
    auto level_it = book.find(price);
    if (level_it != book.end() && level_it->second.empty()) {
        book.erase(level_it);
    }
}

std::optional<Order> OrderBook::find_order(uint64_t order_id) const {
    auto it = order_index_.find(order_id);
    if (it == order_index_.end()) {
        return std::nullopt;
    }
    return it->second;
}

DepthSnapshot OrderBook::get_depth(std::size_t levels) const {
    DepthSnapshot snapshot;
    snapshot.bids.reserve(levels);
    snapshot.asks.reserve(levels);

    std::size_t count = 0;
    for (auto it = bids_.rbegin(); it != bids_.rend() && count < levels; ++it, ++count) {
        uint64_t total_quantity = 0;
        for (const auto& order : it->second) {
            total_quantity += order.quantity;
        }
        snapshot.bids.push_back(BookLevel{it->first, total_quantity});
    }

    count = 0;
    for (auto it = asks_.begin(); it != asks_.end() && count < levels; ++it, ++count) {
        uint64_t total_quantity = 0;
        for (const auto& order : it->second) {
            total_quantity += order.quantity;
        }
        snapshot.asks.push_back(BookLevel{it->first, total_quantity});
    }

    return snapshot;
}

BookSnapshot OrderBook::snapshot(int depth) const {
    BookSnapshot snapshot;
    snapshot.timestamp_ns = 0;
    snapshot.best_bid = get_best_bid();
    snapshot.best_ask = get_best_ask();
    if (!std::isnan(snapshot.best_bid) && !std::isnan(snapshot.best_ask)) {
        snapshot.spread = snapshot.best_ask - snapshot.best_bid;
        snapshot.mid = (snapshot.best_ask + snapshot.best_bid) * 0.5;
    } else {
        snapshot.spread = 0.0;
        snapshot.mid = 0.0;
    }

    const std::size_t max_depth = depth > 0 ? static_cast<std::size_t>(depth) : 0;
    std::size_t count = 0;
    for (auto it = bids_.rbegin(); it != bids_.rend() && count < max_depth; ++it, ++count) {
        uint64_t total_quantity = 0;
        int order_count = 0;
        for (const auto& order : it->second) {
            total_quantity += order.quantity;
            ++order_count;
        }
        snapshot.bids.push_back(PriceLevel{it->first, total_quantity, order_count});
    }

    count = 0;
    for (auto it = asks_.begin(); it != asks_.end() && count < max_depth; ++it, ++count) {
        uint64_t total_quantity = 0;
        int order_count = 0;
        for (const auto& order : it->second) {
            total_quantity += order.quantity;
            ++order_count;
        }
        snapshot.asks.push_back(PriceLevel{it->first, total_quantity, order_count});
    }

    return snapshot;
}

std::vector<Trade> OrderBook::get_trades() {
    return trade_buffer_.drain();
}

std::size_t OrderBook::resting_order_count() const {
    return order_index_.size();
}

}  // namespace matchzero
