#ifndef LOB_JSON_API_HPP
#define LOB_JSON_API_HPP

// JSON serialization and request parsing for the HTTP API.
// Keeps server/main.cpp focused on routing; no external JSON lib required.

#include "types.hpp"
#include <optional>
#include <sstream>
#include <string>

namespace lob {

namespace json {

inline std::string escape(const std::string& s) {
    std::ostringstream out;
    for (char c : s) {
        if (c == '"') out << "\\\"";
        else if (c == '\\') out << "\\\\";
        else if (c == '\n') out << "\\n";
        else out << c;
    }
    return out.str();
}

inline std::string to_json(const L2Snapshot& snap) {
    std::ostringstream out;
    out << "{\"bids\":[";
    for (size_t i = 0; i < snap.bids.size(); ++i) {
        if (i) out << ",";
        out << "{\"price\":" << snap.bids[i].price << ",\"qty\":" << snap.bids[i].qty << "}";
    }
    out << "],\"asks\":[";
    for (size_t i = 0; i < snap.asks.size(); ++i) {
        if (i) out << ",";
        out << "{\"price\":" << snap.asks[i].price << ",\"qty\":" << snap.asks[i].qty << "}";
    }
    out << "]}";
    return out.str();
}

inline std::string to_json(const OrderResult& r) {
    std::ostringstream out;
    out << "{\"accepted\":" << (r.accepted ? "true" : "false")
        << ",\"order_id\":" << r.order_id
        << ",\"remaining_qty\":" << r.remaining_qty
        << ",\"reject_reason\":\"" << escape(r.reject_reason) << "\""
        << ",\"fills\":[";
    for (size_t i = 0; i < r.fills.size(); ++i) {
        if (i) out << ",";
        const auto& f = r.fills[i];
        out << "{\"taker_id\":" << f.taker_id << ",\"maker_id\":" << f.maker_id
            << ",\"price\":" << f.price << ",\"qty\":" << f.qty << "}";
    }
    out << "]}";
    return out.str();
}

inline const char* order_status_str(OrderStatus s) {
    switch (s) {
        case OrderStatus::Open: return "Open";
        case OrderStatus::Partial: return "Partial";
        case OrderStatus::Filled: return "Filled";
        case OrderStatus::Cancelled: return "Cancelled";
    }
    return "?";
}

inline const char* side_str(Side s) {
    return s == Side::Buy ? "Buy" : "Sell";
}

inline std::string to_json_trades(const std::vector<Trade>& trades) {
    std::ostringstream out;
    out << "{\"trades\":[";
    for (size_t i = 0; i < trades.size(); ++i) {
        if (i) out << ",";
        const auto& t = trades[i];
        out << "{\"trade_id\":" << t.trade_id << ",\"taker_id\":" << t.taker_id
            << ",\"maker_id\":" << t.maker_id << ",\"side\":\"" << side_str(t.side) << "\""
            << ",\"price\":" << t.price << ",\"qty\":" << t.qty << "}";
    }
    out << "]}";
    return out.str();
}

inline std::string to_json_orders(const std::vector<OrderInfo>& orders) {
    std::ostringstream out;
    out << "{\"orders\":[";
    for (size_t i = 0; i < orders.size(); ++i) {
        if (i) out << ",";
        const auto& o = orders[i];
        out << "{\"id\":" << o.id << ",\"side\":\"" << side_str(o.side) << "\""
            << ",\"type\":" << (o.type == OrderType::Limit ? "\"Limit\"" : "\"Market\"")
            << ",\"price\":" << o.price << ",\"qty\":" << o.qty << ",\"filled_qty\":" << o.filled_qty
            << ",\"status\":\"" << order_status_str(o.status) << "\"}";
    }
    out << "]}";
    return out.str();
}

inline std::string to_json_position(const Position& pos) {
    std::ostringstream out;
    out << "{\"qty\":" << pos.qty << ",\"avg_cost\":" << pos.avg_cost
        << ",\"realized_pnl\":" << pos.realized_pnl << "}";
    return out.str();
}

// Parsed order request from POST /api/order body.
struct OrderRequest {
    Side side{Side::Buy};
    OrderType type{OrderType::Limit};
    Price price{0};
    Qty qty{0};
};

// Simple key:"value" or key:number extraction; no full JSON parser.
inline std::optional<OrderRequest> parse_order_request(const std::string& body) {
    OrderRequest req;
    auto find_num = [&body](const char* key) -> std::optional<int64_t> {
        auto pos = body.find(key);
        if (pos == std::string::npos) return std::nullopt;
        pos = body.find(":", pos);
        if (pos == std::string::npos) return std::nullopt;
        try {
            return std::stoll(body.substr(pos + 1));
        } catch (...) {
            return std::nullopt;
        }
    };
    if (body.find("\"side\"") != std::string::npos) {
        size_t pos = body.find("\"side\"");
        if (pos != std::string::npos && body.find("Sell", pos) != std::string::npos)
            req.side = Side::Sell;
    }
    if (body.find("\"type\"") != std::string::npos && body.find("Market") != std::string::npos)
        req.type = OrderType::Market;
    auto price = find_num("\"price\"");
    auto qty = find_num("\"qty\"");
    if (qty && *qty > 0) {
        req.qty = *qty;
        if (price) req.price = *price;
        return req;
    }
    return std::nullopt;
}

inline std::optional<OrderId> parse_cancel_request(const std::string& body) {
    auto pos = body.find("\"id\"");
    if (pos == std::string::npos) return std::nullopt;
    pos = body.find(":", pos);
    if (pos == std::string::npos) return std::nullopt;
    try {
        return static_cast<OrderId>(std::stoull(body.substr(pos + 1)));
    } catch (...) {
        return std::nullopt;
    }
}

}  // namespace json
}  // namespace lob

#endif
