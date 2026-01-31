#ifndef LOB_ORDER_BOOK_HPP
#define LOB_ORDER_BOOK_HPP

#include "types.hpp"
#include <cstddef>
#include <map>
#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

namespace lob {

// Limit order book with price-time priority.
// Bids: best = highest price; asks: best = lowest price.
class OrderBook {
public:
    explicit OrderBook(std::size_t max_l2_levels = 10);

    // Submit order; returns fills and remaining (if limit, may rest in book).
    OrderResult submit(Order order);

    // Cancel by order id. Returns true if found and cancelled.
    bool cancel(OrderId id);

    // L2 snapshot: top max_l2_levels on each side.
    L2Snapshot snapshot() const;

    // Best bid/ask (optional if empty).
    std::optional<Price> best_bid() const;
    std::optional<Price> best_ask() const;

    // Spread = best_ask - best_bid; nullopt if either side empty.
    std::optional<Price> spread() const;
    // Mid = (best_bid + best_ask) / 2; nullopt if either side empty.
    std::optional<Price> mid_price() const;

    bool empty() const;

private:
    struct Level {
        Price price{0};
        Qty total_qty{0};
        // (order_id, qty) for price-time priority
        std::vector<std::pair<OrderId, Qty>> orders;
    };

    using BookSide = std::map<Price, Level>;
    using BidsMap = std::map<Price, Level, std::greater<Price>>;
    struct OrderLocation {
        Side side{Side::Buy};
        Price price{0};
        std::size_t level_index{0};
    };

    std::size_t max_l2_levels_;
    BidsMap bids_;    // best bid = begin()
    BookSide asks_;   // best ask = begin()
    std::unordered_map<OrderId, OrderLocation> order_index_;
    OrderId next_id_{1};

    OrderResult match_and_place(Order order);
    void add_resting(OrderId id, Side side, Price price, Qty qty);
    void remove_order(OrderId id);
    // Remove order from a level; updates order_index_ for shifted indices.
    void remove_from_level(Level& level, OrderId id);
};

}  // namespace lob

#endif
