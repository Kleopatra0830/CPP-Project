# Limit Order Book & Matching Engine (C++)

A **production-style** limit order book and matching engine with L2 snapshot, price-time priority, market/limit orders, and cancel.

## Features

- **Limit order book** – Price-time priority (FIFO at each price level)
- **Order types** – Limit and market
- **Cancel** – Cancel by order ID with O(1) lookup
- **L2 snapshot** – Top N levels each side (configurable)
- **Spread / mid** – `spread()` and `mid_price()` when both sides have depth
- **Validation & reject reasons** – Invalid qty/price or duplicate order id returns `reject_reason`
- **Fill reporting** – Taker/maker, price, quantity per fill
- **Matching engine** – Thin wrapper with optional fill callback and order ID assignment
- **Unit tests** – Resting, limit match, market, cancel, price-time priority, reject invalid, market on empty book, spread/mid, partial fill then cancel
- **CLI** – Interactive shell with `help`, `book`, `spread`, `mid`, limit/market orders, cancel
- **Full-stack (optional)** – C++ HTTP server + web frontend: REST API and a single-page UI in the browser
- **Trading** – Trade history, order status (Open/Partial/Filled/Cancelled), position & realized P&L; exposed in CLI, API, and web UI

## How C++ fits in (full-stack)

- **C++** runs the **backend**: the limit order book and matching engine live in a C++ process. Browsers don’t run C++ directly; they run HTML/CSS/JavaScript.
- **Full-stack** here means: a **C++ HTTP server** (REST API) + a **web frontend** (HTML/JS) that calls that API. The UI is just one page that fetches `/api/book`, posts orders to `/api/order`, etc.
- **Alternatives**: You could put a Node or Python server in front and call into the C++ lib via FFI; or compile the LOB to **WebAssembly** and run it in the browser. This repo uses “C++ server + static frontend” so everything stays in one process and one build.

## Build & run

From the `lob/` directory:

**Make (default):**
```bash
make          # build lib + CLI
make test     # build and run unit tests
make run      # run CLI
make clean    # remove build/
```

**CMake:**
```bash
mkdir build && cd build
cmake ..
cmake --build .
ctest         # run unit tests
./lob_cli     # run CLI
```

**Full-stack (C++ server + web UI):**
```bash
cd lob
mkdir build_cmake && cd build_cmake
cmake -DLOB_BUILD_SERVER=ON ..
cmake --build .   # downloads cpp-httplib via FetchContent (needs network/git)
cd ..             # run from lob/ so frontend/ is found
./build_cmake/lob_server [port] [host]
# Open http://localhost:8080 (or your port) in a browser.
```
If FetchContent fails (e.g. no git or sandbox), download [httplib.h](https://github.com/yhirose/cpp-httplib/blob/master/httplib.h) into `lob/third_party/` and build again; CMake will use it. The server serves the API (`/api/book`, `/api/order`, `/api/cancel`, `/api/spread`, `/api/mid`, `/api/trades`, `/api/orders?open=1`, `/api/position`) and the static `frontend/` (L2 book, orders, trades, position & P&L). Run the binary from the `lob/` directory so it can find the `frontend/` folder.

## Design choices 

1. **Fixed-point prices** – `Price`/`Qty` as `int64_t` to avoid float rounding in financial logic.
2. **Correct side ordering** – Bids use `std::map<Price, Level, std::greater<Price>>` so best bid is `begin()`; asks use default `std::map` so best ask is `begin()`.
3. **Price-time priority** – Each level is a queue of `(order_id, qty)`; matching always consumes from the front.
4. **O(1) cancel** – `order_index_` maps `OrderId` → `(side, price, level_index)` so we can remove from the level and fix up indices for later orders at that level.
5. **Clear API** – `OrderBook::submit(Order)` returns `OrderResult` (fills + remaining); `MatchingEngine` adds IDs and an optional fill callback.
6. **L2 snapshot** – Immutable snapshot struct; no exposure of internal book structure.

## CLI commands

| Command | Example | Description |
|--------|---------|-------------|
| `buy QTY PRICE` | `buy 100 5050` | Limit buy |
| `sell QTY PRICE` | `sell 50 5051` | Limit sell |
| `market_buy QTY` | `market_buy 25` | Market buy (hits asks) |
| `market_sell QTY` | `market_sell 10` | Market sell (hits bids) |
| `cancel ID` | `cancel 1` | Cancel order by ID |
| `book` | `book` | Print L2 snapshot |
| `spread` | `spread` | Best ask − best bid |
| `mid` | `mid` | Mid price |
| `orders [all]` | `orders` / `orders all` | Open orders, or all orders |
| `trades` | `trades` | Trade history (last 30) |
| `position` / `pnl` | `position` | Net position, avg cost, realized P&L |
| `help` | `help` | Show commands |
| `quit` | `quit` | Exit |

For system design and layering, see **[ARCHITECTURE.md](ARCHITECTURE.md)** (core vs engine vs entry points, config, optional interfaces).

## Layout

```
lob/
├── include/
│   ├── types.hpp         # OrderId, Price, Qty, Side, OrderType, Order, Fill, L2Snapshot, OrderResult (reject_reason)
│   ├── config.hpp        # EngineConfig, ServerConfig
│   ├── order_book.hpp    # OrderBook (spread, mid_price)
│   ├── matching_engine.hpp  # IMatchingEngine interface + MatchingEngine
│   └── json_api.hpp      # JSON serialization & request parsing (server API)
├── src/
│   ├── order_book.cpp
│   └── matching_engine.cpp
├── cli/
│   └── main.cpp          # CLI entry
├── server/
│   └── main.cpp          # HTTP server (optional, -DLOB_BUILD_SERVER=ON)
├── frontend/
│   └── index.html        # Web UI for full-stack
├── tests/
│   └── test_order_book.cpp
├── Makefile
├── CMakeLists.txt
└── README.md
```
