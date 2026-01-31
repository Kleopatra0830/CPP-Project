// Unit tests for limit order book and matching engine.

#include "matching_engine.hpp"
#include "order_book.hpp"
#include "types.hpp"
#include <cassert>
#include <iostream>

#define ASSERT(x) do { if (!(x)) { std::cerr << "FAIL: " << #x << "\n"; return 1; } } while(0)

int test_limit_order_resting() {
    lob::OrderBook book(5);
    lob::Order o;
    o.side = lob::Side::Buy;
    o.type = lob::OrderType::Limit;
    o.price = 100;
    o.qty = 50;
    auto r = book.submit(o);
    ASSERT(r.accepted);
    ASSERT(r.fills.empty());
    ASSERT(r.remaining_qty == 50);  // resting in book
    auto bb = book.best_bid();
    ASSERT(bb && *bb == 100);
    auto snap = book.snapshot();
    ASSERT(snap.bids.size() == 1 && snap.bids[0].price == 100 && snap.bids[0].qty == 50);
    return 0;
}

int test_limit_match_buy() {
    lob::OrderBook book(5);
    lob::Order sell;
    sell.side = lob::Side::Sell;
    sell.type = lob::OrderType::Limit;
    sell.price = 100;
    sell.qty = 30;
    book.submit(sell);
    lob::Order buy;
    buy.side = lob::Side::Buy;
    buy.type = lob::OrderType::Limit;
    buy.price = 100;
    buy.qty = 20;
    auto r = book.submit(buy);
    ASSERT(r.accepted);
    ASSERT(r.fills.size() == 1);
    ASSERT(r.fills[0].price == 100 && r.fills[0].qty == 20);
    ASSERT(r.remaining_qty == 0);
    auto snap = book.snapshot();
    ASSERT(snap.asks.size() == 1 && snap.asks[0].qty == 10);
    return 0;
}

int test_market_order() {
    lob::OrderBook book(5);
    lob::Order sell;
    sell.side = lob::Side::Sell;
    sell.type = lob::OrderType::Limit;
    sell.price = 99;
    sell.qty = 40;
    book.submit(sell);
    lob::Order mbuy;
    mbuy.side = lob::Side::Buy;
    mbuy.type = lob::OrderType::Market;
    mbuy.qty = 25;
    auto r = book.submit(mbuy);
    ASSERT(r.accepted);
    ASSERT(r.fills.size() == 1 && r.fills[0].qty == 25 && r.fills[0].price == 99);
    ASSERT(r.remaining_qty == 0);
    auto snap = book.snapshot();
    ASSERT(snap.asks.size() == 1 && snap.asks[0].qty == 15);
    return 0;
}

int test_cancel() {
    lob::OrderBook book(5);
    lob::Order o;
    o.side = lob::Side::Buy;
    o.type = lob::OrderType::Limit;
    o.price = 100;
    o.qty = 50;
    o.id = 42;
    book.submit(o);
    ASSERT(book.best_bid() && *book.best_bid() == 100);
    bool ok = book.cancel(42);
    ASSERT(ok);
    ASSERT(!book.best_bid());
    ASSERT(!book.cancel(42));
    return 0;
}

int test_price_time_priority() {
    lob::OrderBook book(5);
    lob::Order a, b, c;
    a.side = b.side = c.side = lob::Side::Sell;
    a.type = b.type = c.type = lob::OrderType::Limit;
    a.price = b.price = c.price = 100;
    a.qty = 10; b.qty = 20; c.qty = 30;
    a.id = 1; b.id = 2; c.id = 3;
    book.submit(a);
    book.submit(b);
    book.submit(c);
    lob::Order buy;
    buy.side = lob::Side::Buy;
    buy.type = lob::OrderType::Limit;
    buy.price = 100;
    buy.qty = 25;
    auto r = book.submit(buy);
    ASSERT(r.fills.size() == 2);
    ASSERT(r.fills[0].maker_id == 1 && r.fills[0].qty == 10);
    ASSERT(r.fills[1].maker_id == 2 && r.fills[1].qty == 15);
    ASSERT(r.remaining_qty == 0);
    return 0;
}

int test_reject_invalid() {
    lob::OrderBook book(5);
    lob::Order o;
    o.side = lob::Side::Buy;
    o.type = lob::OrderType::Limit;
    o.price = 100;
    o.qty = 0;
    auto r = book.submit(o);
    ASSERT(!r.accepted && r.reject_reason == "qty must be positive");
    o.qty = 10;
    o.price = 0;
    r = book.submit(o);
    ASSERT(!r.accepted && r.reject_reason == "limit price must be positive");
    o.price = 100;
    o.id = 1;
    book.submit(o);
    r = book.submit(o);  // same id again
    ASSERT(!r.accepted && r.reject_reason == "duplicate order id");
    return 0;
}

int test_market_empty_book() {
    lob::OrderBook book(5);
    lob::Order mbuy;
    mbuy.side = lob::Side::Buy;
    mbuy.type = lob::OrderType::Market;
    mbuy.qty = 100;
    auto r = book.submit(mbuy);
    ASSERT(r.accepted && r.fills.empty() && r.remaining_qty == 100);
    return 0;
}

int test_spread_mid() {
    lob::OrderBook book(5);
    ASSERT(!book.spread() && !book.mid_price());
    lob::Order b, a;
    b.side = lob::Side::Buy;
    b.type = lob::OrderType::Limit;
    b.price = 100;
    b.qty = 10;
    a.side = lob::Side::Sell;
    a.type = lob::OrderType::Limit;
    a.price = 102;
    a.qty = 10;
    book.submit(b);
    book.submit(a);
    auto sp = book.spread();
    auto mid = book.mid_price();
    ASSERT(sp && *sp == 2);
    ASSERT(mid && *mid == 101);
    return 0;
}

int test_partial_fill_then_cancel() {
    lob::OrderBook book(5);
    lob::Order sell;
    sell.side = lob::Side::Sell;
    sell.type = lob::OrderType::Limit;
    sell.price = 100;
    sell.qty = 50;
    sell.id = 1;
    book.submit(sell);
    lob::Order buy;
    buy.side = lob::Side::Buy;
    buy.type = lob::OrderType::Limit;
    buy.price = 100;
    buy.qty = 20;
    auto r = book.submit(buy);
    ASSERT(r.fills.size() == 1 && r.fills[0].qty == 20 && r.remaining_qty == 0);
    auto snap = book.snapshot();
    ASSERT(snap.asks.size() == 1 && snap.asks[0].qty == 30);
    bool ok = book.cancel(1);
    ASSERT(ok);
    snap = book.snapshot();
    ASSERT(snap.asks.empty());
    return 0;
}

int test_trades_position() {
    lob::MatchingEngine engine(5);
    engine.submit(lob::Side::Sell, lob::OrderType::Limit, 100, 100);
    engine.submit(lob::Side::Buy, lob::OrderType::Limit, 100, 50);
    engine.submit(lob::Side::Buy, lob::OrderType::Limit, 100, 50);
    ASSERT(engine.trades().size() == 2);
    ASSERT(engine.position().qty == 100 && engine.position().avg_cost == 100);
    engine.submit(lob::Side::Buy, lob::OrderType::Limit, 101, 50);
    engine.submit(lob::Side::Sell, lob::OrderType::Limit, 101, 50);
    ASSERT(engine.trades().size() == 3);
    ASSERT(engine.position().qty == 50);
    ASSERT(engine.position().realized_pnl == 50);
    return 0;
}

int main() {
    int failed = 0;
    if (test_limit_order_resting()) { std::cerr << "test_limit_order_resting failed\n"; failed++; }
    if (test_limit_match_buy()) { std::cerr << "test_limit_match_buy failed\n"; failed++; }
    if (test_market_order()) { std::cerr << "test_market_order failed\n"; failed++; }
    if (test_cancel()) { std::cerr << "test_cancel failed\n"; failed++; }
    if (test_price_time_priority()) { std::cerr << "test_price_time_priority failed\n"; failed++; }
    if (test_reject_invalid()) { std::cerr << "test_reject_invalid failed\n"; failed++; }
    if (test_market_empty_book()) { std::cerr << "test_market_empty_book failed\n"; failed++; }
    if (test_spread_mid()) { std::cerr << "test_spread_mid failed\n"; failed++; }
    if (test_partial_fill_then_cancel()) { std::cerr << "test_partial_fill_then_cancel failed\n"; failed++; }
    if (test_trades_position()) { std::cerr << "test_trades_position failed\n"; failed++; }
    if (failed == 0) std::cout << "All order book tests passed.\n";
    return failed;
}
