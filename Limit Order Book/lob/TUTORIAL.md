# Learn This Project (C++ Beginner’s Guide)

This guide walks through the **limit order book (LOB)** project as if you’re new to C++. You’ll see how the code is organized, what the trading ideas are, and how the C++ pieces fit together.

---

## Big picture (30 seconds)

This project is a **trading engine**: it keeps a list of buy and sell orders (the “order book”), and when a new order comes in it **matches** it against the other side—e.g. a buy against existing sells—and reports **fills** (trades). Everything is written in **C++**: types and interfaces in **headers** (`.hpp`), implementation in **source** (`.cpp`), and you build with **Make** or **CMake** to get a CLI, tests, and an optional web server.

**Data flow:**

```
You (or the web UI)  →  CLI or HTTP server  →  MatchingEngine  →  OrderBook
                                                      ↓
                                              trades, position, L2 snapshot
```

The **OrderBook** does the core matching; the **MatchingEngine** wraps it and adds order IDs, trade history, and position/P&L. The CLI and server are just different “front ends” that call the same engine.

---

## Part 1: C++ basics you’ll see here

### 1.1 Headers (.hpp) vs source (.cpp)

- **Header (.hpp)** – Declares *what* exists: types, function names, class layout. Other files `#include` it to know the interface.
- **Source (.cpp)** – Defines *how* it works: function bodies, logic. This is what gets compiled.

Example: `include/order_book.hpp` says “there is a class `OrderBook` with a method `submit(Order)`.”  
`src/order_book.cpp` contains the actual code for `submit` and the rest of the class.

### 1.2 Include guards

In every header you’ll see:

```cpp
#ifndef LOB_TYPES_HPP
#define LOB_TYPES_HPP
// ... content ...
#endif
```

This prevents the same header from being compiled more than once when many files include it.

### 1.3 Namespaces

```cpp
namespace lob {
  // everything here is in the "lob" namespace
}
```

So we use `lob::OrderBook`, `lob::Side::Buy`, etc. It keeps our names separate from the standard library and other code.

### 1.4 Types and structs

- **`using`** – Another name for a type:  
  `using Price = int64_t;` means “when we say `Price`, we mean 64‑bit integer.”
- **`struct`** – A group of data:  
  `struct Order { OrderId id; Side side; Price price; Qty qty; };`
- **`enum class`** – A fixed set of named values:  
  `enum class Side { Buy, Sell };` so we use `Side::Buy` or `Side::Sell` instead of magic numbers.

### 1.5 How building works

1. **Compile**: each `.cpp` → one **object file** (`.o`).
2. **Link**: all `.o` files + libraries → one **executable** (e.g. `lob_cli`, `lob_test`).

The **Makefile** (or **CMake**) runs the compiler and linker for you when you type `make` or `cmake --build .`.

---

## Part 2: What this project does (trading idea)

### 2.1 Limit order book (LOB)

Think of a marketplace:

- **Bids** – “I want to **buy** X shares at **at most** this price.”
- **Asks** – “I want to **sell** X shares at **at least** this price.”

The **order book** is the list of all resting (not yet matched) bids and asks, usually sorted by price.

### 2.2 Matching

When a new order arrives:

- A **buy** can **match** against existing **asks** (sell orders) if the buy price is ≥ the ask price.
- A **sell** can match against existing **bids** if the sell price is ≤ the bid price.

When they match, we create a **trade** (a fill): so‑and‑many shares at such‑and‑such price.  
Whatever doesn’t match **rests** in the book (for limit orders) or is left unfilled (e.g. for market orders).

### 2.3 Order types

- **Limit** – “Only at this price (or better).” Can rest in the book.
- **Market** – “Fill me at whatever price is available.” Doesn’t rest; only matches.

### 2.4 Price–time priority

At the **same price**, the first order in line gets filled first (FIFO). That’s “price–time priority”: best price first, then time at that price.

---

## Part 3: Project layout

```
lob/
├── include/          ← Headers (declarations)
│   ├── types.hpp    ← Shared types: Order, Fill, Side, Price, etc.
│   ├── order_book.hpp
│   └── matching_engine.hpp
├── src/              ← Implementation
│   ├── order_book.cpp
│   └── matching_engine.cpp
├── cli/main.cpp      ← Command-line app
├── tests/            ← Unit tests
├── server/           ← Optional HTTP server
├── frontend/         ← Optional web UI
├── Makefile          ← Build rules (make)
└── CMakeLists.txt    ← Build rules (cmake)
```

- **Core**: `include/` + `src/` = the “library” (order book + matching engine).
- **Programs**: `cli/main.cpp` (CLI), `server/main.cpp` (web server), `tests/test_order_book.cpp` (tests).

---

## Part 4: Walk through the code

### Step 1: Types (`include/types.hpp`)

Open `include/types.hpp`. You’ll see:

- **Type aliases**: `OrderId`, `Price`, `Qty` (all integers – no `float` for money).
- **Enums**: `Side` (Buy/Sell), `OrderType` (Limit/Market), `OrderStatus` (Open/Partial/Filled/Cancelled).
- **Structs**: `Order`, `Fill`, `Trade`, `OrderInfo`, `Position`, `BookLevel`, `L2Snapshot`, `OrderResult`.

These are the “vocabulary” of the system: every other file uses these types.  
**C++ idea**: put shared types in one header so everyone includes the same definitions.

### Step 2: Order book (`include/order_book.hpp` + `src/order_book.cpp`)

The **order book** is the object that:

- Stores bids and asks (per price, then FIFO within each price).
- **Submits** orders: tries to match them, then rests the remainder (for limit orders).
- **Cancels** by order ID.
- Returns an **L2 snapshot** (top N price levels each side) and **best bid/ask**, **spread**, **mid**.

In the header you see the **public API**:

- `submit(Order)` → `OrderResult` (accepted, fills, remaining).
- `cancel(OrderId)` → bool.
- `snapshot()`, `best_bid()`, `best_ask()`, `spread()`, `mid_price()`, `empty()`.

In the `.cpp` you see the **private data** and logic:

- **Bids**: `std::map` with `std::greater<Price>` so the best bid is at `begin()`.
- **Asks**: normal `std::map` so the best ask is at `begin()`.
- **Levels**: each price has a list of (order_id, qty) for FIFO.
- **order_index_**: map from order ID to (side, price, index in level) for O(1) cancel.

**C++ idea**: hide implementation in the `.cpp`; the header is the “contract” for users.

**One order, step by step (buy 50 at 100):**

1. **CLI** (`cli/main.cpp`): User types `buy 50 100`. Code parses it and calls `engine.submit(Side::Buy, OrderType::Limit, 100, 50)`.
2. **MatchingEngine** (`matching_engine.cpp`): Builds an `Order` (id, side, type, price=100, qty=50), calls `book_.submit(order)`, then updates `orders_`, and for each fill calls `on_fill_internal` to append to `trades_` and update `position_`.
3. **OrderBook** (`order_book.cpp`): `submit()` checks qty/price/duplicate id, then calls `match_and_place()`. That loop: look at best ask; if our buy price ≥ ask price, fill as much as possible from the front of that level, emit `Fill`s, reduce remaining qty; repeat until no more match or no more book. If limit and there’s remaining qty, `add_resting()` puts it in the book.
4. **Back to CLI**: Prints “Accepted”, fills, and remaining; or “Rejected” and reason.

So: **CLI → Engine → Book** (submit); **Book → Engine** (fills); **Engine → CLI** (result).

### Step 3: Matching engine (`include/matching_engine.hpp` + `src/matching_engine.cpp`)

The **matching engine** wraps the order book and adds:

- **Order ID assignment** (if you don’t pass one).
- **Optional fill callback** (e.g. to log or send trades elsewhere).
- **Trading state**: list of **trades**, map of **orders** (with status), and **position** (qty, avg cost, realized P&amp;L).

So:

- **OrderBook** = pure matching + book.
- **MatchingEngine** = book + IDs + callbacks + trade/order/position tracking.

**C++ idea**: one class does one job; the engine composes the book and adds “trading” features.

### Step 4: CLI (`cli/main.cpp`)

The CLI is a small program that:

1. Creates a `MatchingEngine`.
2. Reads commands from the user (`buy`, `sell`, `cancel`, `book`, `orders`, `trades`, `position`, etc.).
3. Calls `engine.submit()`, `engine.cancel()`, `engine.snapshot()`, etc., and prints the results.

**C++ idea**: `main()` lives in one `.cpp`; it includes the headers and links with the object files from `src/` to get the real implementation.

### Step 5: Tests (`tests/test_order_book.cpp`)

Each test function:

1. Builds an `OrderBook` or `MatchingEngine`.
2. Submits/cancels orders.
3. Uses `ASSERT(...)` to check the result (e.g. fills, remaining qty, snapshot, position).

**C++ idea**: tests are just another program that uses the same headers and implementation; they’re the “first user” of your API and lock in behavior.

### Step 6: Server + frontend (optional)

- **server/main.cpp** – Uses an HTTP library (e.g. cpp-httplib) to expose REST endpoints (`/api/book`, `/api/order`, `/api/trades`, `/api/position`, etc.) and serves the `frontend/` folder.
- **frontend/index.html** – One page that calls those APIs and shows the book, orders, trades, position.

So the **same C++ engine** is used by: CLI, tests, and HTTP server. The web UI is just a client of the API.

---

## Part 5: Build and run (hands-on)

From the `lob/` directory:

```bash
make          # compile library + CLI
make test     # compile and run tests
make run      # run the CLI
```

In the CLI try:

- `sell 100 100`   → resting sell 100 qty at 100
- `buy 50 100`     → matches 50, no rest
- `book`           → see L2
- `orders`         → open orders
- `trades`         → trade history
- `position`       → net position and P&amp;L

That way you see how the types, order book, and matching engine behave end‑to‑end.

---

## Part 6: Concepts summary

| Concept | Where it lives | What it does |
|--------|----------------|--------------|
| Types (Order, Fill, Side, …) | `include/types.hpp` | Shared vocabulary |
| Order book | `include/order_book.hpp`, `src/order_book.cpp` | Stores bids/asks, match + rest, cancel, L2 |
| Matching engine | `include/matching_engine.hpp`, `src/matching_engine.cpp` | Book + IDs + trades/orders/position |
| CLI | `cli/main.cpp` | Reads commands, calls engine, prints |
| Tests | `tests/test_order_book.cpp` | Asserts correct behavior |
| Server | `server/main.cpp` | HTTP API + serve frontend |
| Frontend | `frontend/index.html` | Web UI over API |

---

## Part 7: What to do next

1. **Change one thing** – e.g. in `types.hpp` add a field to `Order`; in the CLI print it. Rebuild with `make` and run.
2. **Add a test** – in `test_order_book.cpp` add a new `test_...()` and call it from `main()`. Run `make test`.
3. **Trace one order** – Put a limit sell in, then a limit buy that matches. Follow the flow: `cli/main.cpp` → `MatchingEngine::submit` → `OrderBook::submit` → `match_and_place` and back.
4. **Read the Makefile** – See how `build/order_book.o` is built from `src/order_book.cpp` and how the CLI links the `.o` files.

Once you’re comfortable, you can open `src/order_book.cpp` and read `match_and_place` and `add_resting` to see exactly how price–time priority and resting orders are implemented.

---

## Quick reference: C++ terms in this project

- **#include** – Paste the contents of another file (usually a header).
- **namespace** – Prefix for names (e.g. `lob::OrderBook`) to avoid clashes.
- **struct** – A type that groups several member variables.
- **class** – Like struct, but can have private members and methods; we use it for `OrderBook` and `MatchingEngine`.
- **const** – “Doesn’t change”; e.g. `snapshot() const` means the method doesn’t modify the object.
- **std::vector**, **std::map**, **std::unordered_map** – Standard-library containers (dynamic array, sorted map, hash map).
- **std::optional&lt;T&gt;** – Either a value of type `T` or “nothing” (e.g. no best bid yet).
- **return type** – Functions and methods declare what they return (e.g. `OrderResult submit(...)`).
- **std::greater&lt;Price&gt;** – Compare keys in reverse order so `map`’s `begin()` is the *highest* price (used for bids).
- **explicit** – Constructor can’t be used for implicit conversion; e.g. `explicit OrderBook(size_t)` so you don’t accidentally create an `OrderBook` from an int.

If you read the code in the order **types → order_book → matching_engine → cli → tests**, you’ll see how each part uses the previous one and how a full C++ project is structured.
