#!/usr/bin/env python3
import random
import math
from time import time

import matchzero


class PyMarketMaker:
    def __init__(self, book, spread_bps=10, max_inventory=10):
        self.book = book
        self.spread_bps = spread_bps
        self.max_inventory = max_inventory
        self.bid_id = 0
        self.ask_id = 0
        self.next_id = 10_000
        self.inventory = 0
        self.realized = 0.0
        self.fills = 0

    def on_snapshot(self, snap):
        # cancel previous
        if self.bid_id:
            try:
                self.book.cancel_order(self.bid_id)
            except Exception:
                pass
            self.bid_id = 0
        if self.ask_id:
            try:
                self.book.cancel_order(self.ask_id)
            except Exception:
                pass
            self.ask_id = 0

        if snap['best_bid'] is None or snap['best_ask'] is None:
            return
        mid = (snap['best_bid'] + snap['best_ask']) / 2.0
        half_spread = mid * (self.spread_bps / 10000.0) / 2.0
        bid = mid - half_spread
        ask = mid + half_spread
        # post qty 1 on each side
        self.bid_id = self.next_id; self.next_id += 1
        self.ask_id = self.next_id; self.next_id += 1
        self.book.add_order(matchzero.Side.BUY, bid, 1, self.bid_id)
        self.book.add_order(matchzero.Side.SELL, ask, 1, self.ask_id)

    def on_trade(self, trade):
        # trade is a dict
        if trade['buy_order_id'] == self.bid_id:
            # we bought
            self.inventory += trade['quantity']
            self.realized -= trade['price'] * trade['quantity']
            self.fills += trade['quantity']
        if trade['sell_order_id'] == self.ask_id:
            # we sold
            self.inventory -= trade['quantity']
            self.realized += trade['price'] * trade['quantity']
            self.fills += trade['quantity']

    def summary(self):
        avg_fill = 0.0
        if self.fills:
            avg_fill = self.realized / self.fills if self.realized != 0 else 0.0
        return {
            'fills': self.fills,
            'inventory': self.inventory,
            'realized_pnl': self.realized,
            'avg_fill': avg_fill,
        }


def snapshot_to_dict(snap):
    return {
        'best_bid': snap['bids'][0][0] if snap['bids'] else None,
        'best_ask': snap['asks'][0][0] if snap['asks'] else None,
        'bids': snap['bids'],
        'asks': snap['asks'],
    }


def run_backtest(n_ticks=1000):
    book = matchzero.OrderBook()
    trades = []

    def on_trade_cb(t):
        # t is a dict-like object returned by binding 'get_trades' conversion
        trades.append(t)
        mm.on_trade(t)

    book.set_trade_callback(lambda t: on_trade_cb({
        'trade_id': t.trade_id,
        'buy_order_id': t.buy_order_id,
        'sell_order_id': t.sell_order_id,
        'price': t.price,
        'quantity': t.quantity,
        'timestamp_ns': t.timestamp_ns,
    }))

    mm = PyMarketMaker(book, spread_bps=10, max_inventory=10)

    mid = 100.0
    for i in range(1, n_ticks + 1):
        # random walk mid
        mid += random.choice([-0.01, 0.01])
        # add some resting liquidity
        book.add_order(matchzero.Side.BUY, mid - 0.02, 5, i * 10 + 1)
        book.add_order(matchzero.Side.SELL, mid + 0.02, 5, i * 10 + 2)

        # let mm snapshot and post quotes
        snap = snapshot_to_dict(book.get_depth(3))
        snap['best_bid'] = book.get_best_bid()
        snap['best_ask'] = book.get_best_ask()
        mm.on_snapshot(snap)

        # random market orders from others
        if random.random() < 0.4:
            side = matchzero.Side.BUY if random.random() < 0.5 else matchzero.Side.SELL
            book.add_market_order(side, random.randint(1, 3), 1_000_000 + i)

        # drain internal trades (if any) so callback fired
        _ = book.get_trades()

    print('Total trades recorded:', len(trades))
    print('Market maker summary:', mm.summary())


if __name__ == '__main__':
    run_backtest(2000)
