#ifndef FEED_HANDLER_H
#define FEED_HANDLER_H

#include <functional>
#include <thread>
#include <atomic>
#include <chrono>
#include <random>

struct MarketData {
    char symbol[8];
    double price;
    int quantity;
    uint64_t timestamp;
};

class FeedHandler {
private:
    std::atomic<bool> running_;
    std::thread feed_thread_;
    std::function<void(const MarketData&)> callback_;
    std::mt19937 rng_;
    std::uniform_real_distribution<double> price_dist_;
    std::uniform_int_distribution<int> qty_dist_;

    void generate_feed() {
        const char* symbols[] = {"AAPL", "GOOGL", "MSFT", "AMZN"};
        double base_prices[] = {150.0, 2800.0, 380.0, 3300.0};

        while (running_) {
            for (int i = 0; i < 4; ++i) {
                MarketData data;
                snprintf(data.symbol, sizeof(data.symbol), "%s", symbols[i]);
                data.price = base_prices[i] + price_dist_(rng_);
                data.quantity = qty_dist_(rng_);
                data.timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();

                if (callback_) {
                    callback_(data);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

public:
    FeedHandler()
        : running_(false),
          rng_(std::random_device{}()),
          price_dist_(-5.0, 5.0),
          qty_dist_(100, 10000) {}

    ~FeedHandler() {
        stop();
    }

    void start(std::function<void(const MarketData&)> callback) {
        if (running_) return;
        callback_ = callback;
        running_ = true;
        feed_thread_ = std::thread(&FeedHandler::generate_feed, this);
    }

    void stop() {
        if (!running_) return;
        running_ = false;
        if (feed_thread_.joinable()) {
            feed_thread_.join();
        }
    }
};

#endif
