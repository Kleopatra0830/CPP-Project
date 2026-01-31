# System design & architecture

This document describes how the LOB (Limit Order Book) system is structured and how data flows between layers.

## Layered architecture

```
┌─────────────────────────────────────────────────────────────────┐
│  Entry points (CLI, HTTP server)                                │
│  - Parse input, call service, format output                     │
└───────────────────────────────┬─────────────────────────────────┘
                                │
┌───────────────────────────────▼─────────────────────────────────┐
│  Matching engine (service layer)                                │
│  - Order ID assignment, trade/order history, position & P&L     │
│  - Single place that owns “trading” state                       │
└───────────────────────────────┬─────────────────────────────────┘
                                │
┌───────────────────────────────▼─────────────────────────────────┐
│  Order book (core)                                              │
│  - Pure LOB: bids/asks, price–time priority, match & cancel      │
│  - No notion of “trades” or “position”; just order in/out       │
└─────────────────────────────────────────────────────────────────┘
```

- **Core (order book)**  
  `OrderBook` holds resting orders and does matching. It does not assign order IDs, store trade history, or track position. Input: `Order` (with id). Output: `OrderResult` (fills + remaining).

- **Service (matching engine)**  
  `MatchingEngine` owns the book and adds: order ID assignment, fill callback, trade list, order status map, and position/P&L. CLI and server talk only to the engine, not to the book directly.

- **Entry points**  
  - **CLI**: reads lines, parses commands, calls engine, prints results.  
  - **Server**: HTTP routes → parse request → call engine → serialize response.  
  Serialization and request parsing are separated so the server stays thin and the same types can be reused (e.g. for tests or another transport).

## Data flow

1. **Order in**  
   CLI or HTTP sends: side, type, price, qty (and optional client order id).  
   Engine assigns id (if needed), builds `Order`, calls `OrderBook::submit()`.

2. **Matching**  
   Book matches against the opposite side, returns fills + remaining.  
   Engine records trades, updates order status and position, then invokes fill callback if set.

3. **Reads**  
   Book snapshot, spread, mid, open orders, trades, position are all read from the engine.  
   No direct access to the book from entry points.

## Configuration

- **Engine**: e.g. `max_l2_levels` for snapshot depth.  
- **Server**: host, port, frontend dir.  
  Config types live in one place so wiring is explicit and testable.

## Interfaces (optional)

- **IMatchingEngine**: abstract interface (submit, cancel, snapshot, trades, orders, position).  
  `MatchingEngine` implements it. Entry points can depend on the interface for easier testing and future variants (e.g. replay engine, mock).

## Storage

Currently **in-memory only**. The engine holds:
- Resting orders and book state inside `OrderBook`
- Trade history and order status inside `MatchingEngine`

To add persistence you would:
- Introduce a **storage interface** (e.g. append-only log of events, or repository for orders/trades).
- Call it from the engine (or from a wrapper) after each submit/cancel/fill, without changing the core or the public API of the engine.

## File layout (conceptual)

| Layer        | Files / responsibility                          |
|-------------|---------------------------------------------------|
| Core        | `order_book.hpp/cpp`, `types.hpp`                 |
| Service     | `matching_engine.hpp/cpp`                         |
| Config      | `config.hpp` (engine + server settings)           |
| API support | `json_api.hpp` (serialize LOB types, parse body)  |
| Entry: CLI  | `cli/main.cpp`                                   |
| Entry: HTTP | `server/main.cpp` (routes + engine + json_api)   |

This keeps core and engine independent of transport and makes it clear where new features (e.g. persistence or new endpoints) should go.
