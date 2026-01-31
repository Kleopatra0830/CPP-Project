#ifndef LOB_MATCHING_ENGINE_HPP
#define LOB_MATCHING_ENGINE_HPP

#include "config.hpp"
#include "order_book.hpp"
#include "types.hpp"
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace lob {

// Callback for fills (e.g. logging, risk, downstream).
using FillCallback = std::function<void(const Fill&)>;

// Read/write interface for the matching engine (enables testing and alternate implementations).
class IMatchingEngine {
public:
    virtual ~IMatchingEngine() = default;

    virtual OrderResult submit(Side side, OrderType type, Price price, Qty qty,
                               OrderId client_order_id = 0) = 0;
    virtual bool cancel(OrderId order_id) = 0;

    virtual L2Snapshot snapshot() const = 0;
    virtual std::optional<Price> best_bid() const = 0;
    virtual std::optional<Price> best_ask() const = 0;
    virtual std::optional<Price> spread() const = 0;
    virtual std::optional<Price> mid_price() const = 0;
    virtual bool empty() const = 0;

    virtual const std::vector<Trade>& trades() const = 0;
    virtual std::vector<OrderInfo> open_orders() const = 0;
    virtual std::vector<OrderInfo> all_orders() const = 0;
    virtual const Position& position() const = 0;
};

// Matching engine: owns the book, assigns order IDs, tracks trades/orders/position.
class MatchingEngine : public IMatchingEngine {
public:
    explicit MatchingEngine(std::size_t max_l2_levels = 10,
                            FillCallback on_fill = nullptr);
    explicit MatchingEngine(const EngineConfig& config,
                            FillCallback on_fill = nullptr);

    OrderResult submit(Side side, OrderType type, Price price, Qty qty,
                       OrderId client_order_id = 0) override;

    bool cancel(OrderId order_id) override;

    L2Snapshot snapshot() const override;
    std::optional<Price> best_bid() const override;
    std::optional<Price> best_ask() const override;
    std::optional<Price> spread() const override;
    std::optional<Price> mid_price() const override;
    bool empty() const override;

    const std::vector<Trade>& trades() const override { return trades_; }
    std::vector<OrderInfo> open_orders() const override;
    std::vector<OrderInfo> all_orders() const override;
    const Position& position() const override { return position_; }

    OrderBook& book() { return book_; }
    const OrderBook& book() const { return book_; }

private:
    void on_fill_internal(const Fill& f, Side taker_side);
    void update_position(Side side, Price price, Qty qty);

    OrderBook book_;
    OrderId next_id_{1};
    uint64_t next_trade_id_{1};
    FillCallback on_fill_;
    std::vector<Trade> trades_;
    std::unordered_map<OrderId, OrderInfo> orders_;
    Position position_;
};

}  // namespace lob

#endif
