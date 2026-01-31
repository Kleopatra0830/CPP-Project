// Simple CLI for the limit order book and matching engine.
// Commands: buy|sell qty [price], market_buy|market_sell qty, cancel id, book, quit

#include "matching_engine.hpp"
#include "order_book.hpp"
#include "types.hpp"
#include <iostream>
#include <sstream>
#include <string>

namespace {

lob::Side parse_side(const std::string& s) {
    if (s == "buy" || s == "bid") return lob::Side::Buy;
    if (s == "sell" || s == "ask") return lob::Side::Sell;
    throw std::invalid_argument("side must be buy|bid|sell|ask");
}

void print_fills(const lob::OrderResult& r) {
    for (const auto& f : r.fills)
        std::cout << "  fill: taker=" << f.taker_id << " maker=" << f.maker_id
                  << " price=" << f.price << " qty=" << f.qty << "\n";
}

static const char* order_status_str(lob::OrderStatus s) {
    switch (s) {
        case lob::OrderStatus::Open: return "Open";
        case lob::OrderStatus::Partial: return "Partial";
        case lob::OrderStatus::Filled: return "Filled";
        case lob::OrderStatus::Cancelled: return "Cancelled";
    }
    return "?";
}

static const char* const HELP_TEXT =
    "  buy QTY PRICE   | sell QTY PRICE   (limit order)\n"
    "  market_buy QTY  | market_sell QTY  (market order)\n"
    "  cancel ID       (cancel by order id)\n"
    "  book            (L2 snapshot)\n"
    "  spread | mid    (spread / mid price)\n"
    "  orders [all]    (open orders, or all if 'all')\n"
    "  trades          (trade history)\n"
    "  position | pnl  (position & realized P&L)\n"
    "  help | quit\n";

void run_cli() {
    lob::MatchingEngine engine(10, [](const lob::Fill& f) {
        std::cout << "[trade] taker=" << f.taker_id << " maker=" << f.maker_id
                  << " price=" << f.price << " qty=" << f.qty << "\n";
    });

    std::cout << "Limit Order Book CLI. Commands:\n" << HELP_TEXT << "\n";

    std::string line;
    while (std::cout << "> ", std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) continue;
        if (cmd == "quit" || cmd == "q") break;

        try {
            if (cmd == "help" || cmd == "h") {
                std::cout << HELP_TEXT;
                continue;
            }
            if (cmd == "book") {
                auto snap = engine.snapshot();
                std::cout << "--- L2 Book ---\n  Bids: ";
                for (const auto& b : snap.bids)
                    std::cout << "(" << b.price << "@" << b.qty << ") ";
                std::cout << "\n  Asks: ";
                for (const auto& a : snap.asks)
                    std::cout << "(" << a.price << "@" << a.qty << ") ";
                std::cout << "\n";
                continue;
            }
            if (cmd == "spread") {
                auto sp = engine.spread();
                if (sp) std::cout << "spread=" << *sp << "\n";
                else std::cout << "spread=N/A (empty side)\n";
                continue;
            }
            if (cmd == "mid") {
                auto mid = engine.mid_price();
                if (mid) std::cout << "mid=" << *mid << "\n";
                else std::cout << "mid=N/A (empty side)\n";
                continue;
            }
            if (cmd == "orders") {
                std::string arg;
                iss >> arg;
                auto list = (arg == "all") ? engine.all_orders() : engine.open_orders();
                std::cout << "--- Orders ---\n  id side type price qty filled status\n";
                for (const auto& o : list)
                    std::cout << "  " << o.id << " " << (o.side == lob::Side::Buy ? "Buy" : "Sell")
                              << " " << (o.type == lob::OrderType::Limit ? "Limit" : "Market")
                              << " " << o.price << " " << o.qty << " " << o.filled_qty
                              << " " << order_status_str(o.status) << "\n";
                continue;
            }
            if (cmd == "trades") {
                const auto& list = engine.trades();
                std::cout << "--- Trades ---\n  # taker maker side price qty\n";
                int n = 0;
                for (auto it = list.rbegin(); it != list.rend() && n < 30; ++it, ++n)
                    std::cout << "  " << it->trade_id << " " << it->taker_id << " " << it->maker_id
                              << " " << (it->side == lob::Side::Buy ? "Buy" : "Sell")
                              << " " << it->price << " " << it->qty << "\n";
                if (list.empty()) std::cout << "  (none)\n";
                continue;
            }
            if (cmd == "position" || cmd == "pnl") {
                const auto& pos = engine.position();
                std::cout << "position qty=" << pos.qty << " avg_cost=" << pos.avg_cost
                          << " realized_pnl=" << pos.realized_pnl << "\n";
                continue;
            }
            if (cmd == "cancel") {
                lob::OrderId id;
                if (!(iss >> id)) {
                    std::cout << "usage: cancel ORDER_ID\n";
                    continue;
                }
                bool ok = engine.cancel(id);
                std::cout << (ok ? "cancelled " : "order not found ") << id << "\n";
                continue;
            }

            if (cmd == "buy" || cmd == "sell" || cmd == "bid" || cmd == "ask") {
                lob::Qty qty;
                lob::Price price;
                if (!(iss >> qty >> price)) {
                    std::cout << "usage: buy|sell QTY PRICE\n";
                    continue;
                }
                lob::Side side = parse_side(cmd);
                if (qty <= 0 || price <= 0) {
                    std::cout << "error: QTY and PRICE must be positive\n";
                    continue;
                }
                auto r = engine.submit(side, lob::OrderType::Limit, price, qty);
                if (!r.accepted) {
                    std::cout << "rejected: " << r.reject_reason << "\n";
                    continue;
                }
                std::cout << "order_id=" << r.order_id << " remaining=" << r.remaining_qty << "\n";
                print_fills(r);
                continue;
            }

            if (cmd == "market_buy" || cmd == "market_sell") {
                lob::Qty qty;
                if (!(iss >> qty)) {
                    std::cout << "usage: market_buy|market_sell QTY\n";
                    continue;
                }
                if (qty <= 0) {
                    std::cout << "error: QTY must be positive\n";
                    continue;
                }
                lob::Side side = (cmd == "market_buy") ? lob::Side::Buy : lob::Side::Sell;
                auto r = engine.submit(side, lob::OrderType::Market, 0, qty);
                if (!r.accepted) {
                    std::cout << "rejected: " << r.reject_reason << "\n";
                    continue;
                }
                std::cout << "order_id=" << r.order_id << " remaining=" << r.remaining_qty << "\n";
                print_fills(r);
                continue;
            }

            std::cout << "unknown command: " << cmd << "\n";
        } catch (const std::exception& e) {
            std::cout << "error: " << e.what() << "\n";
        }
    }
}

}  // namespace

int main() {
    run_cli();
    return 0;
}
