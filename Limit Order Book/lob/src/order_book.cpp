#include "order_book.hpp"
#include <algorithm>
#include <limits>

namespace lob {

OrderBook::OrderBook(std::size_t max_l2_levels)
    : max_l2_levels_(max_l2_levels) {}

OrderResult OrderBook::submit(Order order) {
    OrderId id = order.id != 0 ? order.id : next_id_++;
    order.id = id;
    if (id >= next_id_) next_id_ = id + 1;

    if (order.qty <= 0) {
        OrderResult r{false, id, {}, 0, "qty must be positive"};
        return r;
    }
    if (order.type == OrderType::Limit && order.price <= 0) {
        OrderResult r{false, id, {}, 0, "limit price must be positive"};
        return r;
    }
    if (order_index_.count(id)) {
        OrderResult r{false, id, {}, 0, "duplicate order id"};
        return r;
    }

    if (order.type == OrderType::Market && order.side == Side::Buy)
        order.price = std::numeric_limits<Price>::max();
    if (order.type == OrderType::Market && order.side == Side::Sell)
        order.price = 0;

    return match_and_place(order);
}

OrderResult OrderBook::match_and_place(Order order) {
    OrderResult result{true, order.id, {}, order.qty, {}};
    Qty remaining = order.qty;

    if (order.side == Side::Buy) {
        // Match against asks: lowest price first
        while (remaining > 0 && !asks_.empty()) {
            auto it = asks_.begin();
            Price ask_price = it->first;
            if (order.type == OrderType::Limit && order.price < ask_price)
                break;
            Level& level = it->second;
            while (remaining > 0 && !level.orders.empty()) {
                auto& front = level.orders.front();
                OrderId maker_id = front.first;
                Qty fill_qty = std::min(remaining, front.second);
                result.fills.push_back({order.id, maker_id, ask_price, fill_qty});
                remaining -= fill_qty;
                front.second -= fill_qty;
                level.total_qty -= fill_qty;
                if (front.second == 0) {
                    order_index_.erase(maker_id);
                    level.orders.erase(level.orders.begin());
                } else {
                    break;
                }
            }
            if (level.orders.empty()) asks_.erase(it);
        }
    } else {
        // Match against bids: highest price first (bids_ is std::greater, so begin() = best)
        while (remaining > 0 && !bids_.empty()) {
            auto it = bids_.begin();
            Price bid_price = it->first;
            if (order.type == OrderType::Limit && order.price > bid_price)
                break;
            Level& level = it->second;
            while (remaining > 0 && !level.orders.empty()) {
                auto& front = level.orders.front();
                OrderId maker_id = front.first;
                Qty fill_qty = std::min(remaining, front.second);
                result.fills.push_back({order.id, maker_id, bid_price, fill_qty});
                remaining -= fill_qty;
                front.second -= fill_qty;
                level.total_qty -= fill_qty;
                if (front.second == 0) {
                    order_index_.erase(maker_id);
                    level.orders.erase(level.orders.begin());
                } else {
                    break;
                }
            }
            if (level.orders.empty()) bids_.erase(it);
        }
    }

    result.remaining_qty = remaining;

    if (remaining > 0 && order.type == OrderType::Limit)
        add_resting(order.id, order.side, order.price, remaining);

    return result;
}

void OrderBook::add_resting(OrderId id, Side side, Price price, Qty qty) {
    if (side == Side::Buy) {
        Level& level = bids_[price];
        level.price = price;
        level.total_qty += qty;
        std::size_t idx = level.orders.size();
        level.orders.push_back({id, qty});
        order_index_[id] = {Side::Buy, price, idx};
    } else {
        Level& asks = asks_[price];
        asks.price = price;
        asks.total_qty += qty;
        std::size_t idx = asks.orders.size();
        asks.orders.push_back({id, qty});
        order_index_[id] = {Side::Sell, price, idx};
    }
}

void OrderBook::remove_from_level(Level& level, OrderId id) {
    for (std::size_t i = 0; i < level.orders.size(); ++i) {
        if (level.orders[i].first == id) {
            level.total_qty -= level.orders[i].second;
            level.orders.erase(level.orders.begin() + static_cast<std::ptrdiff_t>(i));
            for (std::size_t j = i; j < level.orders.size(); ++j)
                order_index_[level.orders[j].first].level_index = j;
            return;
        }
    }
}

void OrderBook::remove_order(OrderId id) {
    auto it = order_index_.find(id);
    if (it == order_index_.end()) return;
    OrderLocation loc = it->second;
    order_index_.erase(it);

    if (loc.side == Side::Buy) {
        auto bit = bids_.find(loc.price);
        if (bit == bids_.end()) return;
        Level& level = bit->second;
        remove_from_level(level, id);
        if (level.orders.empty()) bids_.erase(bit);
    } else {
        auto ait = asks_.find(loc.price);
        if (ait == asks_.end()) return;
        Level& level = ait->second;
        remove_from_level(level, id);
        if (level.orders.empty()) asks_.erase(ait);
    }
}

bool OrderBook::cancel(OrderId id) {
    if (order_index_.find(id) == order_index_.end()) return false;
    remove_order(id);
    return true;
}

L2Snapshot OrderBook::snapshot() const {
    L2Snapshot out;
    std::size_t n = 0;
    for (auto it = bids_.begin(); it != bids_.end() && n < max_l2_levels_; ++it, ++n)
        out.bids.push_back({it->first, it->second.total_qty});
    n = 0;
    for (auto it = asks_.begin(); it != asks_.end() && n < max_l2_levels_; ++it, ++n)
        out.asks.push_back({it->first, it->second.total_qty});
    return out;
}

std::optional<Price> OrderBook::best_bid() const {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::best_ask() const {
    if (asks_.empty()) return std::nullopt;
    return asks_.begin()->first;
}

std::optional<Price> OrderBook::spread() const {
    auto bb = best_bid();
    auto ba = best_ask();
    if (!bb || !ba) return std::nullopt;
    return *ba - *bb;
}

std::optional<Price> OrderBook::mid_price() const {
    auto bb = best_bid();
    auto ba = best_ask();
    if (!bb || !ba) return std::nullopt;
    return (*bb + *ba) / 2;
}

bool OrderBook::empty() const {
    return bids_.empty() && asks_.empty();
}

}  // namespace lob
