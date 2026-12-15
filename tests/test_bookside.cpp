#include <gtest/gtest.h>

#include <vector>

#include "core/bookside.hpp"

TEST(BookSideTest, BuySideOrderingAndPop) {
    engine::BookSide<engine::Side::Buy> bids(256);
    EXPECT_TRUE(bids.Empty());
    EXPECT_EQ(bids.BestIdx(), engine::INVALID_IDX);

    engine::Order o1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 50};
    engine::Order o2{2, 200, engine::Side::Buy, engine::OrderType::GoodTillCancel, 30};
    engine::Order o3{3, 200, engine::Side::Buy, engine::OrderType::GoodTillCancel, 70};
    engine::Order o4{4, 75, engine::Side::Buy, engine::OrderType::GoodTillCancel, 40};

    bids.AddOrder(10, &o1);
    EXPECT_EQ(bids.BestIdx(), 10u);

    bids.AddOrder(200, &o2);
    bids.AddOrder(200, &o3);
    bids.AddOrder(75, &o4);
    EXPECT_EQ(bids.BestIdx(), 200u);
    EXPECT_EQ(bids.BestLevel().total_volume, 100u);
    EXPECT_EQ(bids.BestLevel().head, &o2);

    // Traverse active levels in descending priority order
    EXPECT_EQ(bids.NextActive(200), 75u);
    EXPECT_EQ(bids.NextActive(75), 10u);
    EXPECT_EQ(bids.NextActive(10), engine::INVALID_IDX);

    // Pop FIFO head at level 200
    bids.BestLevel().FillHead(30);
    bids.PopBestHead();
    EXPECT_EQ(bids.BestIdx(), 200u);
    EXPECT_EQ(bids.BestLevel().head, &o3);
    EXPECT_EQ(bids.BestLevel().total_volume, 70u);

    // Pop last order at level 200 -> advances across word boundary to 75
    bids.BestLevel().FillHead(70);
    bids.PopBestHead();
    EXPECT_EQ(bids.BestIdx(), 75u);

    bids.BestLevel().FillHead(40);
    bids.PopBestHead();
    EXPECT_EQ(bids.BestIdx(), 10u);

    bids.BestLevel().FillHead(50);
    bids.PopBestHead();
    EXPECT_TRUE(bids.Empty());
    EXPECT_EQ(bids.BestIdx(), engine::INVALID_IDX);
}

TEST(BookSideTest, SellSideOrderingAndPop) {
    engine::BookSide<engine::Side::Sell> asks(256);
    EXPECT_TRUE(asks.Empty());

    engine::Order o1{1, 200, engine::Side::Sell, engine::OrderType::GoodTillCancel, 50};
    engine::Order o2{2, 5, engine::Side::Sell, engine::OrderType::GoodTillCancel, 20};
    engine::Order o3{3, 130, engine::Side::Sell, engine::OrderType::GoodTillCancel, 80};

    asks.AddOrder(200, &o1);
    asks.AddOrder(5, &o2);
    asks.AddOrder(130, &o3);

    EXPECT_EQ(asks.BestIdx(), 5u);
    EXPECT_EQ(asks.NextActive(5), 130u);
    EXPECT_EQ(asks.NextActive(130), 200u);
    EXPECT_EQ(asks.NextActive(200), engine::INVALID_IDX);

    asks.BestLevel().FillHead(20);
    asks.PopBestHead();
    EXPECT_EQ(asks.BestIdx(), 130u);

    asks.BestLevel().FillHead(80);
    asks.PopBestHead();
    EXPECT_EQ(asks.BestIdx(), 200u);

    asks.BestLevel().FillHead(50);
    asks.PopBestHead();
    EXPECT_TRUE(asks.Empty());
}

TEST(BookSideTest, BitsetWordBoundariesAndEdgeIndices) {
    // Exact multiple of 64 to stress upper boundary (idx == sz - 1 == 191) and idx == 0
    constexpr size_t kSize = 192;
    engine::BookSide<engine::Side::Buy> bids(kSize);
    engine::BookSide<engine::Side::Sell> asks(kSize);

    const std::vector<size_t> edge_indices = {0, 1, 63, 64, 127, 128, 190, 191};
    std::vector<engine::Order> buy_orders;
    std::vector<engine::Order> sell_orders;
    buy_orders.reserve(edge_indices.size());
    sell_orders.reserve(edge_indices.size());

    for (size_t i = 0; i < edge_indices.size(); ++i) {
        size_t idx = edge_indices[i];
        buy_orders.emplace_back(i + 1, static_cast<engine::Price>(idx), engine::Side::Buy, engine::OrderType::GoodTillCancel, 10);
        sell_orders.emplace_back(i + 100, static_cast<engine::Price>(idx), engine::Side::Sell, engine::OrderType::GoodTillCancel, 10);
        bids.AddOrder(idx, &buy_orders.back());
        asks.AddOrder(idx, &sell_orders.back());
    }

    // Walk Buy from 191 down to 0
    size_t cur = bids.BestIdx();
    for (auto it = edge_indices.rbegin(); it != edge_indices.rend(); ++it) {
        ASSERT_EQ(cur, *it);
        cur = bids.NextActive(cur);
    }
    EXPECT_EQ(cur, engine::INVALID_IDX);

    // Walk Sell from 0 up to 191
    cur = asks.BestIdx();
    for (size_t expected : edge_indices) {
        ASSERT_EQ(cur, expected);
        cur = asks.NextActive(cur);
    }
    EXPECT_EQ(cur, engine::INVALID_IDX);

    // Remove all from Buy starting at best (including idx == 0)
    for (auto it = edge_indices.rbegin(); it != edge_indices.rend(); ++it) {
        EXPECT_EQ(bids.BestIdx(), *it);
        size_t pos = static_cast<size_t>(std::distance(edge_indices.begin(), it.base()) - 1);
        bids.RemoveOrder(*it, &buy_orders[pos]);
    }
    EXPECT_TRUE(bids.Empty());

    // Remove all from Sell starting at best (including idx == 191)
    for (size_t i = 0; i < edge_indices.size(); ++i) {
        EXPECT_EQ(asks.BestIdx(), edge_indices[i]);
        asks.RemoveOrder(edge_indices[i], &sell_orders[i]);
    }
    EXPECT_TRUE(asks.Empty());
}

TEST(BookSideTest, RemoveMiddleOrderAndNonBestLevel) {
    engine::BookSide<engine::Side::Buy> bids(128);
    engine::Order o1{1, 50, engine::Side::Buy, engine::OrderType::GoodTillCancel, 10};
    engine::Order o2{2, 50, engine::Side::Buy, engine::OrderType::GoodTillCancel, 20};
    engine::Order o3{3, 50, engine::Side::Buy, engine::OrderType::GoodTillCancel, 30};
    engine::Order o4{4, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 40};

    bids.AddOrder(50, &o1);
    bids.AddOrder(50, &o2);
    bids.AddOrder(50, &o3);
    bids.AddOrder(100, &o4);

    // Remove middle order at non-best level 50
    bids.RemoveOrder(50, &o2);
    EXPECT_EQ(bids.BestIdx(), 100u);
    EXPECT_EQ(bids.Level(50).total_volume, 40u);
    EXPECT_EQ(bids.Level(50).head, &o1);
    EXPECT_EQ(bids.Level(50).tail, &o3);
    EXPECT_EQ(o1.nxt_order, &o3);
    EXPECT_EQ(o3.prev_order, &o1);

    // Remove remaining orders at level 50 -> level 50 deactivates, best stays 100
    bids.RemoveOrder(50, &o1);
    bids.RemoveOrder(50, &o3);
    EXPECT_EQ(bids.BestIdx(), 100u);
    EXPECT_EQ(bids.NextActive(100), engine::INVALID_IDX);
}

TEST(BookSideTest, ResetClearsAllActiveLevels) {
    engine::BookSide<engine::Side::Sell> asks(512);
    engine::Order o1{1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100};
    engine::Order o2{2, 300, engine::Side::Sell, engine::OrderType::GoodTillCancel, 200};

    asks.AddOrder(10, &o1);
    asks.AddOrder(300, &o2);
    ASSERT_FALSE(asks.Empty());

    asks.Reset();
    EXPECT_TRUE(asks.Empty());
    EXPECT_EQ(asks.BestIdx(), engine::INVALID_IDX);
    EXPECT_TRUE(asks.Level(10).Empty());
    EXPECT_EQ(asks.Level(10).total_volume, 0u);
    EXPECT_TRUE(asks.Level(300).Empty());
    EXPECT_EQ(asks.Level(300).total_volume, 0u);
}
