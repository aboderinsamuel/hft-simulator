#ifndef MATCHING_ENGINE_H
#define MATCHING_ENGINE_H

#include "order_book.h"
#include <unordered_map>
#include <functional>
#include <memory>

struct Trade {
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    char symbol[8];
    double price;
    int quantity;
    uint64_t timestamp;
};

class MatchingEngine {
private:
    std::unordered_map<std::string, std::unique_ptr<OrderBook>> books_;
    std::function<void(const Trade&)> trade_callback_;
    uint64_t next_order_id_;

    OrderBook* get_or_create_book(const char* symbol) {
        std::string sym(symbol);
        if (books_.find(sym) == books_.end()) {
            books_[sym] = std::make_unique<OrderBook>(symbol);
        }
        return books_[sym].get();
    }

    void try_match(OrderBook* book) {
        while (true) {
            Order* bid = book->get_top_bid();
            Order* ask = book->get_top_ask();

            if (!bid || !ask) break;
            if (bid->price < ask->price) break;

            // Match orders
            int trade_qty = std::min(bid->quantity, ask->quantity);
            double trade_price = ask->price;  // Take ask price (price-time priority)

            if (trade_callback_) {
                Trade trade;
                trade.buy_order_id = bid->order_id;
                trade.sell_order_id = ask->order_id;
                snprintf(trade.symbol, sizeof(trade.symbol), "%s", book->symbol());
                trade.price = trade_price;
                trade.quantity = trade_qty;
                trade.timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
                trade_callback_(trade);
            }

            // Remove matched quantities
            book->remove_quantity_from_top_bid(trade_qty);
            book->remove_quantity_from_top_ask(trade_qty);
        }
    }

public:
    MatchingEngine() : next_order_id_(1) {}

    void set_trade_callback(std::function<void(const Trade&)> callback) {
        trade_callback_ = callback;
    }

    uint64_t submit_order(const char* symbol, Side side, double price, int quantity) {
        Order order;
        order.order_id = next_order_id_++;
        snprintf(order.symbol, sizeof(order.symbol), "%s", symbol);
        order.side = side;
        order.price = price;
        order.quantity = quantity;
        order.timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        OrderBook* book = get_or_create_book(symbol);
        book->add_order(order);
        try_match(book);

        return order.order_id;
    }

    bool get_best_bid_ask(const char* symbol, double& bid_price, int& bid_qty,
                          double& ask_price, int& ask_qty) {
        auto it = books_.find(symbol);
        if (it == books_.end()) return false;

        OrderBook* book = it->second.get();
        bool has_bid = book->get_best_bid(bid_price, bid_qty);
        bool has_ask = book->get_best_ask(ask_price, ask_qty);

        return has_bid || has_ask;
    }
};

#endif
