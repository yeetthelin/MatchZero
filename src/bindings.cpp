#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "order_book.h"

namespace py = pybind11;
using namespace matchzero;

PYBIND11_MODULE(matchzero, m) {
    m.doc() = "MatchZero C++ order book bindings";

    py::enum_<Side>(m, "Side")
        .value("BUY", Side::BUY)
        .value("SELL", Side::SELL)
        .export_values();

    py::class_<Order>(m, "Order")
        .def_readonly("order_id", &Order::order_id)
        .def_readonly("side", &Order::side)
        .def_readonly("price", &Order::price)
        .def_readonly("quantity", &Order::quantity)
        .def_readonly("timestamp_ns", &Order::timestamp_ns)
        .def_readonly("trader_id", &Order::trader_id);

    py::class_<Trade>(m, "Trade")
        .def_readonly("trade_id", &Trade::trade_id)
        .def_readonly("buy_order_id", &Trade::buy_order_id)
        .def_readonly("sell_order_id", &Trade::sell_order_id)
        .def_readonly("price", &Trade::price)
        .def_readonly("quantity", &Trade::quantity)
        .def_readonly("timestamp_ns", &Trade::timestamp_ns);

    py::class_<OrderBook>(m, "OrderBook")
        .def(py::init<>())
        .def("add_order", &OrderBook::add_order,
             py::arg("side"), py::arg("price"), py::arg("quantity"), py::arg("order_id"),
             py::arg("trader_id") = 0, py::arg("timestamp_ns") = 0)
        .def("add_market_order", &OrderBook::add_market_order,
             py::arg("side"), py::arg("quantity"), py::arg("order_id"),
             py::arg("trader_id") = 0, py::arg("timestamp_ns") = 0)
        .def("cancel_order", &OrderBook::cancel_order)
        .def("modify_order", &OrderBook::modify_order)
        .def("get_best_bid", &OrderBook::get_best_bid)
        .def("get_best_ask", &OrderBook::get_best_ask)
        .def("get_depth", [](const OrderBook &b, std::size_t levels){
            auto d = b.get_depth(levels);
            py::dict out;
            py::list bids;
            py::list asks;
            for (const auto &lv : d.bids) bids.append(py::make_tuple(lv.price, lv.quantity));
            for (const auto &lv : d.asks) asks.append(py::make_tuple(lv.price, lv.quantity));
            out["bids"] = bids;
            out["asks"] = asks;
            return out;
        })
        .def("get_trades", [](OrderBook &b){
            auto trades = b.get_trades();
            py::list out;
            for (const auto &t : trades) {
                py::dict d;
                d["trade_id"] = t.trade_id;
                d["buy_order_id"] = t.buy_order_id;
                d["sell_order_id"] = t.sell_order_id;
                d["price"] = t.price;
                d["quantity"] = t.quantity;
                d["timestamp_ns"] = t.timestamp_ns;
                out.append(d);
            }
            return out;
        })
        .def("set_trade_callback", [](OrderBook &b, py::function f){
            b.set_trade_callback([f](const Trade &t){
                py::gil_scoped_acquire a;
                f(py::cast(t));
            });
        });

    m.def("set_trade_callback", [](OrderBook &b, py::function f){
        b.set_trade_callback([f](const Trade &t){
            py::gil_scoped_acquire a;
            f(py::cast(t));
        });
    });
}
