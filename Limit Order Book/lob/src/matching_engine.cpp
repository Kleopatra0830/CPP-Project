#include "matching_engine.hpp"
#include <algorithm>

namespace lob {

MatchingEngine::MatchingEngine(std::size_t max_l2_levels, FillCallback on_fill)
    : book_(max_l2_levels), on_fill_(std::move(on_fill)) {}

MatchingEngine::MatchingEngine(const EngineConfig& config, FillCallback on_fill)
    : MatchingEngine(config.max_l2_levels, std::move(on_fill)) {}

void MatchingEngine::update_position(Side side, Price price, Qty qty) {
    if (side == Side::Buy) {
        if (position_.qty >= 0) {
            position_.avg_cost = (position_.qty == 0)
                ? price
                : (position_.avg_cost * position_.qty + price * qty) / (position_.qty + qty);
            position_.qty += qty;
        } else {
            Qty close = std::min(qty, -position_.qty);
            position_.realized_pnl += close * (position_.avg_cost - price);  // profit when cover cheaper
            qty -= close;
            position_.qty += close;
            if (qty > 0) {
                position_.qty += qty;
                position_.avg_cost = price;
            }
        }
    } else {
        if (position_.qty > 0) {
            Qty close = std::min(qty, position_.qty);
            position_.realized_pnl += close * (price - position_.avg_cost);
            position_.qty -= close;
            qty -= close;
        }
        if (qty > 0) {
            position_.qty -= qty;
            position_.avg_cost = price;
        }
    }
}

void MatchingEngine::on_fill_internal(const Fill& f, Side taker_side) {
    Trade tr;
    tr.trade_id = next_trade_id_++;
    tr.taker_id = f.taker_id;
    tr.maker_id = f.maker_id;
    tr.side = taker_side;
    tr.price = f.price;
    tr.qty = f.qty;
    trades_.push_back(tr);
    update_position(taker_side, f.price, f.qty);
    auto it = orders_.find(f.maker_id);
    if (it != orders_.end()) {
        it->second.filled_qty += f.qty;
        if (it->second.filled_qty >= it->second.qty)
            it->second.status = OrderStatus::Filled;
    }
    if (on_fill_) on_fill_(f);
}

OrderResult MatchingEngine::submit(Side side, OrderType type, Price price,
                                  Qty qty, OrderId client_order_id) {
    Order order;
    order.id = (client_order_id != 0) ? client_order_id : next_id_++;
    order.side = side;
    order.type = type;
    order.price = price;
    order.qty = qty;

    OrderResult result = book_.submit(order);
    Qty filled = qty - result.remaining_qty;

    OrderInfo info;
    info.id = order.id;
    info.side = side;
    info.type = type;
    info.price = price;
    info.qty = qty;
    info.filled_qty = filled;
    if (result.remaining_qty == 0)
        info.status = filled > 0 ? OrderStatus::Filled : OrderStatus::Open;
    else
        info.status = filled > 0 ? OrderStatus::Partial : OrderStatus::Open;
    orders_[order.id] = info;

    for (const auto& f : result.fills)
        on_fill_internal(f, side);

    return result;
}

bool MatchingEngine::cancel(OrderId order_id) {
    if (!book_.cancel(order_id)) return false;
    auto it = orders_.find(order_id);
    if (it != orders_.end()) it->second.status = OrderStatus::Cancelled;
    return true;
}

std::vector<OrderInfo> MatchingEngine::open_orders() const {
    std::vector<OrderInfo> out;
    for (const auto& p : orders_) {
        if (p.second.status == OrderStatus::Open || p.second.status == OrderStatus::Partial)
            out.push_back(p.second);
    }
    std::sort(out.begin(), out.end(), [](const OrderInfo& a, const OrderInfo& b) { return a.id < b.id; });
    return out;
}

std::vector<OrderInfo> MatchingEngine::all_orders() const {
    std::vector<OrderInfo> out;
    for (const auto& p : orders_) out.push_back(p.second);
    std::sort(out.begin(), out.end(), [](const OrderInfo& a, const OrderInfo& b) { return a.id < b.id; });
    return out;
}

L2Snapshot MatchingEngine::snapshot() const {
    return book_.snapshot();
}

std::optional<Price> MatchingEngine::best_bid() const {
    return book_.best_bid();
}

std::optional<Price> MatchingEngine::best_ask() const {
    return book_.best_ask();
}

std::optional<Price> MatchingEngine::spread() const {
    return book_.spread();
}

std::optional<Price> MatchingEngine::mid_price() const {
    return book_.mid_price();
}

bool MatchingEngine::empty() const {
    return book_.empty();
}

}  // namespace lob
