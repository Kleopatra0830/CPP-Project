#ifndef LOB_TYPES_HPP
#define LOB_TYPES_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace lob {

using OrderId = uint64_t;
using Price = int64_t;   // fixed-point or cents; avoid float for money
using Qty = int64_t;

enum class Side : uint8_t { Buy, Sell };

enum class OrderType : uint8_t { Limit, Market };

// Market order: use Price = 0 or sentinel; matching uses "cross any price"
constexpr Price MARKET_PRICE = 0;

struct Order {
    OrderId id{0};
    Side side{Side::Buy};
    OrderType type{OrderType::Limit};
    Price price{0};
    Qty qty{0};
    // Optional: client tag, symbol, etc.
};

// One fill (trade) from matching
struct Fill {
    OrderId taker_id{0};
    OrderId maker_id{0};
    Price price{0};
    Qty qty{0};
};

// Trade record for history (includes side of taker for position)
struct Trade {
    uint64_t trade_id{0};
    OrderId taker_id{0};
    OrderId maker_id{0};
    Side side{Side::Buy};  // taker side
    Price price{0};
    Qty qty{0};
};

enum class OrderStatus : uint8_t { Open, Partial, Filled, Cancelled };

// Tracked order for trading UI
struct OrderInfo {
    OrderId id{0};
    Side side{Side::Buy};
    OrderType type{OrderType::Limit};
    Price price{0};
    Qty qty{0};
    Qty filled_qty{0};
    OrderStatus status{OrderStatus::Open};
};

// Single-instrument position and P&L
struct Position {
    Qty qty{0};           // net position (+ long, - short)
    Price avg_cost{0};    // volume-weighted avg cost (for long)
    Price realized_pnl{0}; // cumulative realized P&L
};

// L2 book level: price + total quantity at that price
struct BookLevel {
    Price price{0};
    Qty qty{0};
};

// Full L2 snapshot: top N levels each side
struct L2Snapshot {
    std::vector<BookLevel> bids;
    std::vector<BookLevel> asks;
};

// Outcome of submitting an order
struct OrderResult {
    bool accepted{false};
    OrderId order_id{0};
    std::vector<Fill> fills;
    Qty remaining_qty{0};  // unfilled size (resting in book counts as remaining)
    std::string reject_reason;  // set when accepted == false
};

}  // namespace lob

#endif
