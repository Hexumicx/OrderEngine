# OrderEngine

A low-latency, single-threaded **Limit Order Book & Matching Engine** written in **C++23**, built around cache-friendly custom data structures and a **zero-heap-allocation hot path**.

On a single **2.61 GHz** x86-64 core (pinned via `taskset`):
- **Throughput:** **37.7M** passive GTC adds/sec (`26.5 ns/op`), **56.4M** cancels/sec (`17.7 ns/op`), and **32.2M** mixed ops/sec (`31.1 ns/op`, executing **23.4k real trades** per 100k commands)
- **Tail Latency (`__rdtsc()`):** **40 ns** p50 | **198 ns** p99 | **493 ns** p99.9 across 100k steady-state mixed commands
- **Verified:** 33 GoogleTest unit & differential fuzz tests (25,000-command oracle fuzzer + 30,000-op hash map differential test) passing cleanly under **ASan + UBSan** in GitHub Actions CI

---

## Features

- **Price-Time (FIFO) Priority Matching** across bid and ask books
- **Order Types:**
  - `GoodTillCancel` (GTC) — matches aggressively, rests remaining quantity on the book
  - `FillAndKill` (FAK / IOC) — matches immediately, cancels any unfilled remainder
  - `FillOrKill` (FOK) — pre-validates full liquidity in $O(\text{active levels})$ via per-level `total_volume` before matching
- **Exchange-Realistic `ModifyOrder` (FIX / CME Total-Quantity Semantics):**
  - **Quantity reduction at the same price** updates `remaining_quantity` and `PriceLevel::total_volume` **in place**, preserving FIFO queue priority
  - **Quantity increase or price change** performs cancel-replace (loses FIFO priority and matches if crossing)
  - **In-flight fill handling:** modifying `quantity <= filled_quantity` cancels the remaining resting order immediately
- **Operations:** `AddOrder`, `CancelOrder`, `ModifyOrder`, `GetMidPrice`, and $O(1)$ `Reset`
- **Exception-Free Hot Path:** Returns C++23 `std::expected<void, OrderError>` with a 1-byte `OrderError` enum (`DuplicateOrderId`, `OrderNotFound`, `PriceOutOfRange`, `PoolExhausted`, `InvalidQuantity`)

---

## Architecture & Low-Latency Design Decisions

```text
Inbound Order ──► OrderBook::AddOrder()
                     │
                     ├── Stack-local Order ──► MatchTrades() ──► Caller-owned Trades& buffer (0 allocs)
                     │                               │
                     │                               ▼ (if GTC & unfilled)
                     ├── Pool (mmap + MADV_HUGEPAGE, bump-pointer + free-list) ──► Order*
                     ├── BookSide<Side::Buy / Sell> (direct price array + 64-bit active bitset)
                     │        └── PriceLevel (intrusive doubly-linked FIFO list + uint64_t total_volume)
                     └── OrderMap (open-addressing linear-probing hash table, 16 B slots)
```

| Component | Replaces | Key Optimization & Tradeoff |
|---|---|---|
| **[`BookSide<Side>`](include/core/bookside.hpp)** | `std::map<Price, PriceLevel>` | Direct tick-indexed flat array (`price - min_price_`) for $O(1)$ price lookup. Tracks active levels in a `std::vector<uint64_t>` bitset and uses hardware bit-scanning (`std::countl_zero` / `std::countr_zero`) to jump 64 ticks per cycle when top-of-book empties. `template <Side>` + `if constexpr` eliminates Buy/Sell branching at compile time. |
| **[`PriceLevel`](include/core/order.hpp)** | `std::list<Order>` | Intrusive doubly-linked list embedded directly inside `Order` (`prev_order`, `nxt_order`) for $O(1)$ FIFO append, pop, and mid-queue cancel with zero node allocations. Maintains `uint64_t total_volume` (fits inside 24 bytes with zero extra padding) for fast FOK checks. |
| **[`OrderMap`](include/core/ordermap.hpp)** | `std::unordered_map<OrderId, Order*>` | Contiguous open-addressing hash table with 16-byte slots (4 slots per 64-byte cache line), power-of-2 capacity sized for L3 residency (4 MB default), Fibonacci hashing, and tombstone-free **backward-shift deletion**. `Erase()` returns `Order*` directly for single-probe cancels. |
| **[`Pool`](include/core/pool.hpp)** | `new` / `delete` | Pre-allocated anonymous `mmap` arena with Linux `MADV_HUGEPAGE` (2 MB THP to reduce TLB misses) and startup page pre-faulting. Uses a bump-pointer + intrusive free-list hybrid for $O(1)$ `Allocate`, `Deallocate`, and `Reset`, with `std::construct_at` / `std::destroy_at` for well-defined object lifetimes. |
| **Zero-Alloc Hot Path** | Returning `std::vector<Trade>` | Incoming orders match on the stack first (pool allocation only occurs if a GTC order rests). Trade output writes into a caller-owned reusable `Trades&` buffer (`out_trades.clear()`), eliminating per-call heap allocations. |

---

## Benchmarks

### Environment & Workload
- **CPU:** 12 × 2611.2 MHz x86-64 (L1d 48 KiB, L1i 32 KiB, L2 1280 KiB, L3 12 MiB), WSL2 Linux
- **Build:** Release (`-O3`), C++23, pinned to a single core (`taskset -c 2`)
- **Workloads ([`WorkloadGenerator.hpp`](benchmarks/WorkloadGenerator.hpp)):**
  - `BM_AddOrderGTC`: 100,000 passive GTC orders across 170 price levels
  - `BM_CancelOrder`: 100,000 cancels across 1,000 price levels
  - `BM_OrderBook` / `bench_latency`: 100,000 steady-state mixed commands (after 20,000-order warmup) — ~52k Adds (20% aggressive crossing GTC/FAK/FOK), ~38k Cancels, ~9.6k Modifies, executing **23,425 trades** against ~10k resting orders

### Throughput Optimization Progression (Google Benchmark)

| Optimization Stage | `BM_AddOrderGTC` | `BM_CancelOrder` | `BM_OrderBook` *(~23.4k trades)* |
|---|---|---|---|
| **Baseline** (`std::map` + `std::list` + `std::unordered_map`) | 4.56M/s *(219 ns)* | 9.81M/s *(102 ns)* | — *(pre-crossing workload)* |
| **+ `mmap` `Pool` & Intrusive `PriceLevel`** | 12.31M/s *(81.2 ns)* | 9.25M/s *(108.1 ns)* | 9.69M/s *(103.2 ns)* |
| **+ Zero-Alloc `Trades&` Buffer** | 22.04M/s *(45.4 ns)* | 14.97M/s *(66.8 ns)* | 14.37M/s *(69.6 ns)* |
| **+ Custom Flat `OrderMap` (1-probe cancel)** | 22.28M/s *(44.9 ns)* | 14.48M/s *(69.1 ns)* | 21.74M/s *(46.0 ns)* |
| **+ Flat `BookSide` + Bitset + In-Place `ModifyOrder`** | **37.68M/s *(26.5 ns)*** | **56.37M/s *(17.7 ns)*** | **32.20M/s *(31.1 ns)*** |

### Per-Operation Tail Latency (`bench_latency`, `__rdtsc()` / `__rdtscp()`)

Measured individually per command over 100,000 steady-state mixed commands (after an unmeasured warmup pass to stabilize CPU clocks and caches, with calibrated `lfence + rdtsc / rdtscp + lfence` overhead subtracted):

| Operation | Count | Avg | p50 | p90 | p99 | p99.9 |
|---|---:|---:|---:|---:|---:|---:|
| **Passive Add** | 42,048 | 51.5 ns | 33 ns | 109 ns | 179 ns | 489 ns |
| **Aggressive Add** *(matching)* | 10,122 | 61.9 ns | 42 ns | 118 ns | 267 ns | 501 ns |
| **Cancel** | 38,222 | 55.3 ns | 44 ns | 101 ns | 174 ns | 489 ns |
| **Modify** | 9,608 | 87.3 ns | 74 ns | 132 ns | 227 ns | 520 ns |
| **Overall** | **100,000** | **57.5 ns** | **40 ns** | **109 ns** | **198 ns** | **493 ns** |

*(Note: Individual `max` outliers of ~20–35 µs occur on WSL2 due to Windows Hyper-V vCPU preemption and non-isolated Linux timer ticks; bare-metal Linux with `isolcpus` / `nohz_full` eliminates those host-scheduler spikes.)*

---

## Testing & Verification

- **Unit Test Suites (33 GoogleTest cases across 4 suites):**
  - [`test_pool.cpp`](tests/test_pool.cpp): allocation/deallocation, free-list reuse, pool exhaustion, `Reset()`, move construction & assignment
  - [`test_ordermap.cpp`](tests/test_ordermap.cpp): `OrderId == 0`, duplicate rejection, multi-growth `ReHash()`, `Clear()`, and a **30,000-op differential test vs. `std::unordered_map`** verifying backward-shift deletion across wrap-around
  - [`test_bookside.cpp`](tests/test_bookside.cpp): Buy/Sell priority ordering, `PopBestHead`, bitset word boundaries (`0`, `63`/`64`, `127`/`128`, `sz - 1`), mid-queue removals, and `Reset()`
  - [`test_orderbook.cpp`](tests/test_orderbook.cpp): FIFO matching, partial fills, multi-level sweeps, FAK, FOK (fill & reject), all `OrderError`s, Convention A `ModifyOrder` priority rules, and a **25,000-command differential fuzz test** comparing `OrderBook` trade-for-trade against a brute-force `std::vector` reference oracle
- **Sanitizers & CI:** [`.github/workflows/ci.yml`](.github/workflows/ci.yml) builds all targets and runs the full test suite under both **Release** and **AddressSanitizer + UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`)** on every push and pull request.

---

## Project Structure

```text
OrderEngine/
├── .github/workflows/ci.yml    # GitHub Actions CI (Release + ASan/UBSan)
├── include/
│   ├── common.hpp              # OrderId, Price, Quantity, Side, OrderType
│   └── core/
│       ├── order.hpp           # Order & intrusive PriceLevel
│       ├── pool.hpp            # mmap + MADV_HUGEPAGE object pool
│       ├── ordermap.hpp        # Flat open-addressing hash map (Fibonacci hash + backward-shift delete)
│       ├── bookside.hpp        # Direct-indexed price array + 64-bit active bitset
│       ├── orderbook.hpp       # OrderBook interface & OrderError
│       └── tradeinfo.hpp       # Trade & Trades definitions
├── src/
│   ├── core/orderbook.cpp      # Matching engine implementation
│   └── main.cpp
├── tests/
│   ├── test_orderbook.cpp      # Unit tests + 25k-command differential fuzz test
│   ├── test_bookside.cpp       # BookSide & bitset boundary tests
│   ├── test_ordermap.cpp       # OrderMap unit + 30k-op differential tests
│   └── test_pool.cpp           # Memory pool & move-semantics tests
└── benchmarks/
    ├── WorkloadGenerator.hpp   # Configurable synthetic market workload generator
    ├── bench_orderbook.cpp     # Google Benchmark throughput suite
    └── bench_latency.cpp       # __rdtsc() per-operation tail-latency harness
```

---

## Build, Test & Benchmark

### Requirements
- Linux (uses `mmap` / `MADV_HUGEPAGE` and x86-64 `__rdtsc()` for latency benchmarks)
- C++23-capable compiler (GCC 13+ or Clang 17+)
- CMake 3.15+ *(GoogleTest and Google Benchmark are fetched automatically via `FetchContent`)*

### Build & Run Tests (Release)
```bash
cmake -B build_release -DCMAKE_BUILD_TYPE=Release
cmake --build build_release -j
ctest --test-dir build_release --output-on-failure
```

### Run Tests Under ASan + UBSan
```bash
cmake -B build_asan \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build_asan --target orderbook_tests -j
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ctest --test-dir build_asan --output-on-failure
```

### Run Benchmarks
Pin to a single core to minimize OS scheduler jitter:
```bash
# Throughput (Google Benchmark)
taskset -c 2 ./build_release/benchmarks/orderbook_benchmarks

# Per-operation tail latency (__rdtsc)
taskset -c 2 ./build_release/benchmarks/bench_latency
```

---

## Potential Extensions

- **NASDAQ ITCH 5.0 Binary Replay:** Zero-copy `mmap` feed reader with C++23 `std::byteswap` for historical market-data replay
- **Lock-Free SPSC Ring Buffer:** Cache-line-padded acquire/release queue decoupling feed parsing from the single-threaded matching core
- **L1/L2 Market Data Snapshots:** Direct top-of-book and $N$-level aggregated depth queries backed by `BookSide::NextActive()` and `total_volume`
