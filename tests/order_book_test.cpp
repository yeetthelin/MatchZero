#include "order_book.h"

#include <cmath>

#include <gtest/gtest.h>

using matchzero::DepthSnapshot;
using matchzero::OrderBook;
using matchzero::Side;

TEST(OrderBookTest, AddsLimitOrderAndTracksBestBidAsk) {
    OrderBook book;

    EXPECT_TRUE(book.add_order(Side::BUY, 100.0, 10, 1, 42, 1000));
    EXPECT_DOUBLE_EQ(book.get_best_bid(), 100.0);
    EXPECT_TRUE(std::isnan(book.get_best_ask()));

    EXPECT_TRUE(book.add_order(Side::SELL, 101.0, 7, 2, 43, 1001));
    EXPECT_DOUBLE_EQ(book.get_best_ask(), 101.0);

    const DepthSnapshot depth = book.get_depth(1);
    ASSERT_EQ(depth.bids.size(), 1u);
    ASSERT_EQ(depth.asks.size(), 1u);
    EXPECT_DOUBLE_EQ(depth.bids.front().price, 100.0);
    EXPECT_EQ(depth.bids.front().quantity, 10u);
    EXPECT_DOUBLE_EQ(depth.asks.front().price, 101.0);
    EXPECT_EQ(depth.asks.front().quantity, 7u);
}

TEST(OrderBookTest, MatchesMarketOrderWithPriceTimePriority) {
    OrderBook book;

    EXPECT_TRUE(book.add_order(Side::SELL, 101.0, 4, 10, 1, 1000));
    EXPECT_TRUE(book.add_order(Side::SELL, 101.0, 6, 11, 2, 1001));

    EXPECT_TRUE(book.add_market_order(Side::BUY, 7, 20, 3, 2000));

    const auto trades = book.get_trades();
    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].buy_order_id, 20u);
    EXPECT_EQ(trades[0].sell_order_id, 10u);
    EXPECT_EQ(trades[0].quantity, 4u);
    EXPECT_EQ(trades[1].sell_order_id, 11u);
    EXPECT_EQ(trades[1].quantity, 3u);

    EXPECT_EQ(book.resting_order_count(), 1u);
    EXPECT_DOUBLE_EQ(book.get_best_ask(), 101.0);

    const DepthSnapshot depth = book.get_depth(1);
    ASSERT_EQ(depth.asks.size(), 1u);
    EXPECT_EQ(depth.asks.front().quantity, 3u);
}

TEST(OrderBookTest, CancelsOrdersById) {
    OrderBook book;

    EXPECT_TRUE(book.add_order(Side::BUY, 99.0, 5, 100, 7, 10));
    EXPECT_TRUE(book.cancel_order(100));
    EXPECT_FALSE(book.cancel_order(100));
    EXPECT_TRUE(std::isnan(book.get_best_bid()));
    EXPECT_EQ(book.resting_order_count(), 0u);
}

TEST(OrderBookTest, ModifiesOrderByCancelAndReinsert) {
    OrderBook book;

    EXPECT_TRUE(book.add_order(Side::SELL, 105.0, 8, 200, 9, 50));
    EXPECT_TRUE(book.modify_order(200, 103.0, 3, 60));

    EXPECT_DOUBLE_EQ(book.get_best_ask(), 103.0);
    const auto depth = book.get_depth(1);
    ASSERT_EQ(depth.asks.size(), 1u);
    EXPECT_EQ(depth.asks.front().quantity, 3u);
}
