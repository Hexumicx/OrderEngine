#include <gtest/gtest.h>

#include "core/ordermap.hpp"

TEST(OrderMapTest, InsertAndErase) {
    engine::OrderMap order_map;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    order_map.Insert(order1.order_id, &order1);
    EXPECT_NE(order_map.Find(order1.order_id), nullptr);
    EXPECT_TRUE(order_map.Contains(order1.order_id));

    engine::Order* erased_order = order_map.Erase(order1.order_id);
    EXPECT_EQ(erased_order, &order1);
    EXPECT_FALSE(order_map.Contains(order1.order_id));
}

TEST(OrderMapTest, InsertDuplicate) {
    engine::OrderMap order_map;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    order_map.Insert(order1.order_id, &order1);
    EXPECT_FALSE(order_map.Insert(order1.order_id, &order1)); 
}

TEST(OrderMapTest, EraseNonExistent) {
    engine::OrderMap order_map;
    EXPECT_EQ(order_map.Erase(999), nullptr); 
}

TEST(OrderMapTest, Rehashing) {
    engine::OrderMap order_map(4); 
    engine::Order* orders[10];
    for (uint32_t i = 0; i < 10; ++i) {
        engine::Order order{i + 1, 10 + i, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
        orders[i] = &order;
        order_map.Insert(orders[i]->order_id, orders[i]);
    }
    for (uint32_t i = 0; i < 10; ++i) {
        EXPECT_NE(order_map.Find(orders[i]->order_id), nullptr);
    }
}