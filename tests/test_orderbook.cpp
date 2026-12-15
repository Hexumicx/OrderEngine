#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <limits>
#include <random>
#include <vector>

#include "core/orderbook.hpp"

namespace {

// Brute-force O(N) reference oracle with zero custom data structures.
// Used for differential fuzz testing against engine::OrderBook.
class ReferenceOrderBook {
   public:
    ReferenceOrderBook(engine::Price min_price, engine::Price max_price)
        : min_price_(min_price), max_price_(max_price) {}

    std::expected<void, engine::OrderError> AddOrder(engine::OrderId order_id, engine::Price price, engine::Side side,
                                                     engine::OrderType order_type, engine::Quantity quantity,
                                                     engine::Trades& out_trades) {
        out_trades.clear();
        if (quantity == 0) return std::unexpected(engine::OrderError::InvalidQuantity);
        if (FindIndex(order_id) != orders_.size()) return std::unexpected(engine::OrderError::DuplicateOrderId);
        if (price < min_price_ || price >= max_price_) return std::unexpected(engine::OrderError::PriceOutOfRange);

        if (order_type == engine::OrderType::FillOrKill && !CanFullyMatch(price, side, quantity)) {
            return {};
        }

        engine::Quantity remaining = quantity;
        while (remaining > 0) {
            size_t best_idx = FindBestOpposite(price, side);
            if (best_idx == orders_.size()) break;

            RefOrder& resting = orders_[best_idx];
            engine::Quantity match_qty = std::min(remaining, resting.remaining_quantity);
            remaining -= match_qty;
            resting.remaining_quantity -= match_qty;

            if (side == engine::Side::Buy) {
                out_trades.push_back(engine::Trade{order_id, resting.order_id, resting.price, match_qty});
            } else {
                out_trades.push_back(engine::Trade{resting.order_id, order_id, resting.price, match_qty});
            }

            if (resting.remaining_quantity == 0) {
                orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(best_idx));
            }
        }

        if (remaining > 0 && order_type == engine::OrderType::GoodTillCancel) {
            orders_.push_back(RefOrder{order_id, price, side, order_type, quantity, remaining, next_seq_++});
        }
        return {};
    }

    bool CancelOrder(engine::OrderId order_id) {
        size_t idx = FindIndex(order_id);
        if (idx == orders_.size()) return false;
        orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(idx));
        return true;
    }

    std::expected<void, engine::OrderError> ModifyOrder(engine::OrderId order_id, engine::Price price,
                                                        engine::Quantity quantity, engine::Trades& out_trades) {
        out_trades.clear();
        if (price < min_price_ || price >= max_price_) return std::unexpected(engine::OrderError::PriceOutOfRange);

        size_t idx = FindIndex(order_id);
        if (idx == orders_.size()) return std::unexpected(engine::OrderError::OrderNotFound);

        RefOrder& existing = orders_[idx];
        engine::Quantity filled = existing.quantity - existing.remaining_quantity;
        if (quantity <= filled) {
            orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(idx));
            return {};
        }

        engine::Quantity new_remaining = quantity - filled;
        if (price == existing.price && new_remaining <= existing.remaining_quantity) {
            existing.remaining_quantity = new_remaining;
            existing.quantity = quantity;
            return {};
        }

        engine::Side side = existing.side;
        engine::OrderType order_type = existing.order_type;
        orders_.erase(orders_.begin() + static_cast<std::ptrdiff_t>(idx));
        return AddOrder(order_id, price, side, order_type, new_remaining, out_trades);
    }

    engine::Price GetMidPrice() const noexcept {
        bool has_bid = false;
        bool has_ask = false;
        engine::Price best_bid = 0;
        engine::Price best_ask = std::numeric_limits<engine::Price>::max();

        for (const auto& o : orders_) {
            if (o.side == engine::Side::Buy) {
                if (!has_bid || o.price > best_bid) {
                    best_bid = o.price;
                    has_bid = true;
                }
            } else {
                if (!has_ask || o.price < best_ask) {
                    best_ask = o.price;
                    has_ask = true;
                }
            }
        }
        if (!has_bid && !has_ask) return 0;
        if (has_bid && has_ask) return best_bid + (best_ask - best_bid) / 2;
        return has_bid ? best_bid : best_ask;
    }

    size_t Size() const noexcept { return orders_.size(); }

    void Reset() noexcept {
        orders_.clear();
        next_seq_ = 1;
    }

   private:
    struct RefOrder {
        engine::OrderId order_id;
        engine::Price price;
        engine::Side side;
        engine::OrderType order_type;
        engine::Quantity quantity;
        engine::Quantity remaining_quantity;
        uint64_t seq;
    };

    size_t FindIndex(engine::OrderId order_id) const noexcept {
        for (size_t i = 0; i < orders_.size(); ++i) {
            if (orders_[i].order_id == order_id) return i;
        }
        return orders_.size();
    }

    bool CanFullyMatch(engine::Price price, engine::Side side, engine::Quantity qty) const noexcept {
        uint64_t avail = 0;
        for (const auto& o : orders_) {
            if (side == engine::Side::Buy && o.side == engine::Side::Sell && o.price <= price) {
                avail += o.remaining_quantity;
            } else if (side == engine::Side::Sell && o.side == engine::Side::Buy && o.price >= price) {
                avail += o.remaining_quantity;
            }
            if (avail >= qty) return true;
        }
        return false;
    }

    size_t FindBestOpposite(engine::Price price, engine::Side side) const noexcept {
        size_t best = orders_.size();
        for (size_t i = 0; i < orders_.size(); ++i) {
            const auto& o = orders_[i];
            if (side == engine::Side::Buy) {
                if (o.side != engine::Side::Sell || o.price > price) continue;
                if (best == orders_.size() || o.price < orders_[best].price ||
                    (o.price == orders_[best].price && o.seq < orders_[best].seq)) {
                    best = i;
                }
            } else {
                if (o.side != engine::Side::Buy || o.price < price) continue;
                if (best == orders_.size() || o.price > orders_[best].price ||
                    (o.price == orders_[best].price && o.seq < orders_[best].seq)) {
                    best = i;
                }
            }
        }
        return best;
    }

    engine::Price min_price_;
    engine::Price max_price_;
    std::vector<RefOrder> orders_;
    uint64_t next_seq_ = 1;
};

}  // namespace

TEST(OrderBookTest, AddBuyOrder) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    auto out = book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
    EXPECT_TRUE(trades.empty());
}

TEST(OrderBookTest, AddSellOrder) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    auto out = book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
    EXPECT_TRUE(trades.empty());
}

TEST(OrderBookTest, FIFOOrderMatch) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(2, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.AddOrder(3, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    ASSERT_TRUE(out.has_value());
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].bid_order_id, 3u);
    EXPECT_EQ(trades[0].ask_order_id, 1u);
    EXPECT_EQ(trades[0].price, 10u);
    EXPECT_EQ(trades[0].quantity, 100u);
}

TEST(OrderBookTest, TradesSuccess) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.AddOrder(2, 8, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    ASSERT_TRUE(out.has_value());
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].quantity, 100u);
    EXPECT_EQ(trades[0].price, 10u);
    EXPECT_EQ(trades[0].bid_order_id, 1u);
    EXPECT_EQ(trades[0].ask_order_id, 2u);
}

TEST(OrderBookTest, PartialFillAndMultiLevelSweep) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    book.AddOrder(1, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 40, trades);
    book.AddOrder(2, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 60, trades);
    book.AddOrder(3, 102, engine::Side::Sell, engine::OrderType::GoodTillCancel, 50, trades);
    book.AddOrder(4, 105, engine::Side::Sell, engine::OrderType::GoodTillCancel, 50, trades);

    // Sweep 120 shares up to price 103: fills #1 (40), #2 (60), partial #3 (20); #3 rests 30, #4 untouched
    auto out = book.AddOrder(10, 103, engine::Side::Buy, engine::OrderType::GoodTillCancel, 120, trades);
    ASSERT_TRUE(out.has_value());
    ASSERT_EQ(trades.size(), 3u);

    EXPECT_EQ(trades[0].ask_order_id, 1u);
    EXPECT_EQ(trades[0].price, 100u);
    EXPECT_EQ(trades[0].quantity, 40u);

    EXPECT_EQ(trades[1].ask_order_id, 2u);
    EXPECT_EQ(trades[1].price, 100u);
    EXPECT_EQ(trades[1].quantity, 60u);

    EXPECT_EQ(trades[2].ask_order_id, 3u);
    EXPECT_EQ(trades[2].price, 102u);
    EXPECT_EQ(trades[2].quantity, 20u);

    EXPECT_EQ(book.GetOrderLookup().Size(), 2u);  // #3 (remaining 30) and #4 (remaining 50)
    EXPECT_FALSE(book.GetOrderLookup().Contains(10));
}

TEST(OrderBookTest, FillAndKillPartialThenCancelRemainder) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    book.AddOrder(1, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 30, trades);
    auto out = book.AddOrder(2, 100, engine::Side::Buy, engine::OrderType::FillAndKill, 100, trades);
    ASSERT_TRUE(out.has_value());
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].quantity, 30u);

    // Remaining 70 must NOT rest on the book
    EXPECT_TRUE(book.GetOrderLookup().Empty());
    EXPECT_EQ(book.GetMidPrice(), 0u);
}

TEST(OrderBookTest, FillOrKillSuccessAndReject) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    book.AddOrder(1, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 40, trades);
    book.AddOrder(2, 101, engine::Side::Sell, engine::OrderType::GoodTillCancel, 50, trades);

    // Needs 91 shares, only 90 available -> rejected cleanly with 0 trades, book untouched
    auto reject = book.AddOrder(3, 101, engine::Side::Buy, engine::OrderType::FillOrKill, 91, trades);
    ASSERT_TRUE(reject.has_value());
    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.GetOrderLookup().Size(), 2u);

    // Needs 90 shares, 90 available across 2 levels -> fills completely
    auto fill = book.AddOrder(4, 101, engine::Side::Buy, engine::OrderType::FillOrKill, 90, trades);
    ASSERT_TRUE(fill.has_value());
    ASSERT_EQ(trades.size(), 2u);
    EXPECT_EQ(trades[0].quantity, 40u);
    EXPECT_EQ(trades[1].quantity, 50u);
    EXPECT_TRUE(book.GetOrderLookup().Empty());
}

TEST(OrderBookTest, ErrorCodes) {
    engine::OrderBook book(10, 100);
    engine::Trades trades;
    trades.reserve(64);

    auto zero_qty = book.AddOrder(1, 50, engine::Side::Buy, engine::OrderType::GoodTillCancel, 0, trades);
    ASSERT_FALSE(zero_qty.has_value());
    EXPECT_EQ(zero_qty.error(), engine::OrderError::InvalidQuantity);

    auto below_min = book.AddOrder(1, 9, engine::Side::Buy, engine::OrderType::GoodTillCancel, 10, trades);
    ASSERT_FALSE(below_min.has_value());
    EXPECT_EQ(below_min.error(), engine::OrderError::PriceOutOfRange);

    auto at_max = book.AddOrder(1, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 10, trades);
    ASSERT_FALSE(at_max.has_value());
    EXPECT_EQ(at_max.error(), engine::OrderError::PriceOutOfRange);

    ASSERT_TRUE(book.AddOrder(1, 50, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades).has_value());
    auto dup = book.AddOrder(1, 50, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    ASSERT_FALSE(dup.has_value());
    EXPECT_EQ(dup.error(), engine::OrderError::DuplicateOrderId);

    auto not_found = book.ModifyOrder(999, 50, 50, trades);
    ASSERT_FALSE(not_found.has_value());
    EXPECT_EQ(not_found.error(), engine::OrderError::OrderNotFound);

    // Out-of-range ModifyOrder must NOT cancel the existing order
    auto bad_mod = book.ModifyOrder(1, 100, 50, trades);
    ASSERT_FALSE(bad_mod.has_value());
    EXPECT_EQ(bad_mod.error(), engine::OrderError::PriceOutOfRange);
    EXPECT_TRUE(book.GetOrderLookup().Contains(1));
}

TEST(OrderBookTest, CancelOrderSuccessAndFailure) {
    engine::OrderBook book(1, 100);
    engine::Trades trades;
    trades.reserve(64);

    EXPECT_FALSE(book.CancelOrder(1));
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(book.CancelOrder(1));
    EXPECT_FALSE(book.CancelOrder(1));

    auto out = book.AddOrder(2, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
    EXPECT_TRUE(trades.empty());
}

TEST(OrderBookTest, ModifyOrderInPlacePreservesPriority) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    // Order #1 rests ahead of Order #2 at price 100
    book.AddOrder(1, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(2, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);

    // Reduce #1 qty from 100 -> 40 at same price: MUST preserve FIFO priority ahead of #2
    auto mod = book.ModifyOrder(1, 100, 40, trades);
    ASSERT_TRUE(mod.has_value());
    EXPECT_TRUE(trades.empty());

    // Incoming Buy for 40 should fill #1 (NOT #2!)
    auto out = book.AddOrder(3, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 40, trades);
    ASSERT_TRUE(out.has_value());
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].ask_order_id, 1u);
    EXPECT_EQ(trades[0].quantity, 40u);
}

TEST(OrderBookTest, ModifyOrderQtyIncreaseLosesPriority) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    book.AddOrder(1, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 50, trades);
    book.AddOrder(2, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 50, trades);

    // Increase #1 qty from 50 -> 80: loses priority, moves behind #2
    ASSERT_TRUE(book.ModifyOrder(1, 100, 80, trades).has_value());

    // Incoming Buy for 50 should now fill #2 first
    ASSERT_TRUE(book.AddOrder(3, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 50, trades).has_value());
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].ask_order_id, 2u);
}

TEST(OrderBookTest, ModifyOrderAfterPartialFillConventionA) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    // Order #1: total 100, then 40 fills -> filled=40, remaining=60
    book.AddOrder(1, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(2, 100, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(3, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 40, trades);
    ASSERT_EQ(trades.size(), 1u);

    // Modify #1 total qty from 100 -> 70 (new remaining = 70 - 40 = 30), preserves priority
    ASSERT_TRUE(book.ModifyOrder(1, 100, 70, trades).has_value());
    EXPECT_EQ(book.GetOrderLookup().Find(1)->remaining_quantity, 30u);

    // Modify #1 total qty to 40 (<= filled 40) -> cancels #1 immediately
    ASSERT_TRUE(book.ModifyOrder(1, 100, 40, trades).has_value());
    EXPECT_FALSE(book.GetOrderLookup().Contains(1));

    // Remaining order #2 still intact
    EXPECT_TRUE(book.GetOrderLookup().Contains(2));
}

TEST(OrderBookTest, ModifyOrderPriceCrossesAndMatches) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);

    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(2, 11, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.ModifyOrder(1, 11, 100, trades);
    ASSERT_TRUE(out.has_value());
    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].bid_order_id, 1u);
    EXPECT_EQ(trades[0].ask_order_id, 2u);
    EXPECT_EQ(trades[0].price, 11u);
}

TEST(OrderBookTest, MidPriceAndReset) {
    engine::OrderBook book(10, 500);
    engine::Trades trades;
    trades.reserve(64);

    EXPECT_EQ(book.GetMidPrice(), 0u);
    book.AddOrder(1, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 10, trades);
    EXPECT_EQ(book.GetMidPrice(), 100u);
    book.AddOrder(2, 110, engine::Side::Sell, engine::OrderType::GoodTillCancel, 10, trades);
    EXPECT_EQ(book.GetMidPrice(), 105u);

    book.Reset();
    EXPECT_EQ(book.GetMidPrice(), 0u);
    EXPECT_TRUE(book.GetOrderLookup().Empty());
}

TEST(OrderBookTest, DifferentialFuzzVsReferenceOracle) {
    constexpr engine::Price kMinPrice = 50;
    constexpr engine::Price kMaxPrice = 250;  // Crosses multiple 64-bit bitset words

    engine::OrderBook fast_book(kMinPrice, kMaxPrice);
    ReferenceOrderBook ref_book(kMinPrice, kMaxPrice);

    engine::Trades fast_trades;
    engine::Trades ref_trades;
    fast_trades.reserve(64);
    ref_trades.reserve(64);

    std::mt19937 rng{98765};
    std::uniform_int_distribution<int> op_dist(1, 100);
    std::uniform_int_distribution<engine::Price> price_dist(kMinPrice - 2, kMaxPrice + 2);
    std::uniform_int_distribution<engine::Quantity> qty_dist(0, 150);
    std::uniform_int_distribution<int> type_dist(1, 100);
    std::uniform_int_distribution<int> side_dist(0, 1);

    std::vector<engine::OrderId> known_ids;
    known_ids.reserve(5'000);
    engine::OrderId next_id = 0;  // Intentionally starts at 0 to test OrderId == 0

    auto AssertTradesEqual = [&](int step) {
        ASSERT_EQ(fast_trades.size(), ref_trades.size()) << "Trade count mismatch at step " << step;
        for (size_t i = 0; i < fast_trades.size(); ++i) {
            ASSERT_EQ(fast_trades[i].bid_order_id, ref_trades[i].bid_order_id) << "Step " << step << " trade " << i;
            ASSERT_EQ(fast_trades[i].ask_order_id, ref_trades[i].ask_order_id) << "Step " << step << " trade " << i;
            ASSERT_EQ(fast_trades[i].price, ref_trades[i].price) << "Step " << step << " trade " << i;
            ASSERT_EQ(fast_trades[i].quantity, ref_trades[i].quantity) << "Step " << step << " trade " << i;
        }
    };

    for (int step = 0; step < 25'000; ++step) {
        // Periodically test Reset()
        if (step > 0 && step % 5'000 == 0) {
            fast_book.Reset();
            ref_book.Reset();
            known_ids.clear();
            ASSERT_EQ(fast_book.GetMidPrice(), ref_book.GetMidPrice());
            ASSERT_EQ(fast_book.GetOrderLookup().Size(), ref_book.Size());
            continue;
        }

        int roll = op_dist(rng);
        if (roll <= 55 || known_ids.empty()) {
            // AddOrder (occasionally duplicate ID)
            engine::OrderId id = next_id++;
            if (!known_ids.empty() && roll <= 3) {
                std::uniform_int_distribution<size_t> idx_dist(0, known_ids.size() - 1);
                id = known_ids[idx_dist(rng)];
            }

            engine::Side side = side_dist(rng) == 0 ? engine::Side::Buy : engine::Side::Sell;
            engine::Price price = price_dist(rng);
            engine::Quantity qty = qty_dist(rng);

            int t_roll = type_dist(rng);
            engine::OrderType type = engine::OrderType::GoodTillCancel;
            if (t_roll > 85) {
                type = engine::OrderType::FillOrKill;
            } else if (t_roll > 70) {
                type = engine::OrderType::FillAndKill;
            }

            auto fast_res = fast_book.AddOrder(id, price, side, type, qty, fast_trades);
            auto ref_res = ref_book.AddOrder(id, price, side, type, qty, ref_trades);

            ASSERT_EQ(fast_res.has_value(), ref_res.has_value()) << "AddOrder result mismatch at step " << step;
            if (!fast_res.has_value()) {
                ASSERT_EQ(fast_res.error(), ref_res.error()) << "AddOrder error mismatch at step " << step;
            }
            AssertTradesEqual(step);

            if (fast_book.GetOrderLookup().Contains(id)) {
                known_ids.push_back(id);
            }
        } else if (roll <= 80) {
            // CancelOrder
            std::uniform_int_distribution<size_t> idx_dist(0, known_ids.size() - 1);
            engine::OrderId id = (roll <= 77) ? known_ids[idx_dist(rng)] : (next_id + 1000);

            bool fast_ok = fast_book.CancelOrder(id);
            bool ref_ok = ref_book.CancelOrder(id);
            ASSERT_EQ(fast_ok, ref_ok) << "CancelOrder mismatch at step " << step;
        } else {
            // ModifyOrder (mix of same-price qty changes and new-price moves)
            std::uniform_int_distribution<size_t> idx_dist(0, known_ids.size() - 1);
            engine::OrderId id = known_ids[idx_dist(rng)];

            engine::Price new_price = price_dist(rng);
            if (auto* existing = fast_book.GetOrderLookup().Find(id); existing != nullptr && roll <= 92) {
                new_price = existing->price;  // Heavily exercise in-place qty reduction & increase!
            }
            engine::Quantity new_qty = qty_dist(rng);

            auto fast_res = fast_book.ModifyOrder(id, new_price, new_qty, fast_trades);
            auto ref_res = ref_book.ModifyOrder(id, new_price, new_qty, ref_trades);

            ASSERT_EQ(fast_res.has_value(), ref_res.has_value()) << "ModifyOrder result mismatch at step " << step;
            if (!fast_res.has_value()) {
                ASSERT_EQ(fast_res.error(), ref_res.error()) << "ModifyOrder error mismatch at step " << step;
            }
            AssertTradesEqual(step);
        }

        ASSERT_EQ(fast_book.GetMidPrice(), ref_book.GetMidPrice()) << "MidPrice mismatch at step " << step;
        ASSERT_EQ(fast_book.GetOrderLookup().Size(), ref_book.Size()) << "Book size mismatch at step " << step;
    }
}
