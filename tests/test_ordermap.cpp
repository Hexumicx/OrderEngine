#include <gtest/gtest.h>

#include <random>
#include <unordered_map>
#include <vector>

#include "core/ordermap.hpp"

TEST(OrderMapTest, InsertAndErase) {
    engine::OrderMap order_map;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    EXPECT_TRUE(order_map.Insert(order1.order_id, &order1));
    EXPECT_EQ(order_map.Find(order1.order_id), &order1);
    EXPECT_TRUE(order_map.Contains(order1.order_id));
    EXPECT_EQ(order_map.Size(), 1u);

    engine::Order* erased_order = order_map.Erase(order1.order_id);
    EXPECT_EQ(erased_order, &order1);
    EXPECT_FALSE(order_map.Contains(order1.order_id));
    EXPECT_TRUE(order_map.Empty());
}

TEST(OrderMapTest, InsertDuplicate) {
    engine::OrderMap order_map;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    EXPECT_TRUE(order_map.Insert(order1.order_id, &order1));
    EXPECT_FALSE(order_map.Insert(order1.order_id, &order1));
    EXPECT_EQ(order_map.Size(), 1u);
}

TEST(OrderMapTest, EraseNonExistent) {
    engine::OrderMap order_map;
    EXPECT_EQ(order_map.Erase(999), nullptr);
    EXPECT_EQ(order_map.Size(), 0u);
}

TEST(OrderMapTest, KeyZeroSupported) {
    engine::OrderMap order_map(1024);
    EXPECT_EQ(order_map.Find(0), nullptr);
    EXPECT_EQ(order_map.Erase(0), nullptr);
    EXPECT_EQ(order_map.Size(), 0u);

    engine::Order order0{0, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 50};
    EXPECT_TRUE(order_map.Insert(0, &order0));
    EXPECT_EQ(order_map.Find(0), &order0);
    EXPECT_EQ(order_map.Size(), 1u);

    EXPECT_EQ(order_map.Erase(0), &order0);
    EXPECT_EQ(order_map.Find(0), nullptr);
    EXPECT_EQ(order_map.Erase(0), nullptr);
    EXPECT_TRUE(order_map.Empty());
}

TEST(OrderMapTest, RehashingAcrossMultipleGrowths) {
    engine::OrderMap order_map(1024);  // Rehashes at 512 and 1024
    constexpr size_t kCount = 2'000;
    std::vector<engine::Order> orders;
    orders.reserve(kCount);

    for (size_t i = 0; i < kCount; ++i) {
        orders.emplace_back(i, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 10);
        EXPECT_TRUE(order_map.Insert(i, &orders.back()));
    }
    EXPECT_EQ(order_map.Size(), kCount);

    for (size_t i = 0; i < kCount; ++i) {
        EXPECT_EQ(order_map.Find(i), &orders[i]);
    }
}

TEST(OrderMapTest, ClearAndReuse) {
    engine::OrderMap order_map(1024);
    std::vector<engine::Order> orders;
    orders.reserve(200);
    for (size_t i = 0; i < 200; ++i) {
        orders.emplace_back(i, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 5);
        ASSERT_TRUE(order_map.Insert(i, &orders.back()));
    }

    order_map.Clear();
    EXPECT_TRUE(order_map.Empty());
    EXPECT_EQ(order_map.Size(), 0u);
    for (size_t i = 0; i < 200; ++i) {
        EXPECT_EQ(order_map.Find(i), nullptr);
        EXPECT_TRUE(order_map.Insert(i, &orders[i]));
    }
    EXPECT_EQ(order_map.Size(), 200u);
}

TEST(OrderMapTest, DifferentialVsStdUnorderedMap) {
    engine::OrderMap map(1024);
    std::unordered_map<engine::OrderId, engine::Order*> ref;

    constexpr size_t kKeySpace = 2'500;
    std::vector<engine::Order> storage;
    storage.reserve(kKeySpace);
    for (size_t i = 0; i < kKeySpace; ++i) {
        storage.emplace_back(i, 100, engine::Side::Buy, engine::OrderType::GoodTillCancel, 10);
    }

    std::mt19937 rng{12345};
    std::uniform_int_distribution<size_t> key_dist(0, kKeySpace - 1);
    std::uniform_int_distribution<int> op_dist(0, 99);

    for (int step = 0; step < 30'000; ++step) {
        engine::OrderId key = key_dist(rng);
        int op = op_dist(rng);

        if (op < 45) {
            bool got = map.Insert(key, &storage[key]);
            bool expected = ref.emplace(key, &storage[key]).second;
            ASSERT_EQ(got, expected) << "Insert mismatch at step " << step << " key " << key;
        } else if (op < 80) {
            engine::Order* got = map.Erase(key);
            auto it = ref.find(key);
            engine::Order* expected = nullptr;
            if (it != ref.end()) {
                expected = it->second;
                ref.erase(it);
            }
            ASSERT_EQ(got, expected) << "Erase mismatch at step " << step << " key " << key;
        } else {
            engine::Order* got = map.Find(key);
            auto it = ref.find(key);
            engine::Order* expected = it != ref.end() ? it->second : nullptr;
            ASSERT_EQ(got, expected) << "Find mismatch at step " << step << " key " << key;
        }
        ASSERT_EQ(map.Size(), ref.size());
    }

    // Verify all remaining entries
    for (size_t k = 0; k < kKeySpace; ++k) {
        auto it = ref.find(k);
        engine::Order* expected = it != ref.end() ? it->second : nullptr;
        EXPECT_EQ(map.Find(k), expected);
    }
}
