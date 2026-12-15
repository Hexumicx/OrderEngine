#include <gtest/gtest.h>

#include "core/pool.hpp"

TEST(PoolTest, AllocateAndDeallocate) {
    engine::Pool pool;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    engine::Order* order_ptr = pool.Allocate(order1);
    pool.Deallocate(order_ptr);
}

TEST(PoolTest, FreeListReuse) {
    engine::Pool pool;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    engine::Order* order_ptr1 = pool.Allocate(order1);
    pool.Deallocate(order_ptr1);

    engine::Order order2{2, 20, engine::Side::Sell, engine::OrderType::FillAndKill, 50};
    engine::Order* order_ptr2 = pool.Allocate(order2);

    EXPECT_EQ(order_ptr1, order_ptr2);
}

TEST(PoolTest, PoolExhaustion) {
    engine::Pool pool(2);
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    engine::Order order2{2, 20, engine::Side::Sell, engine::OrderType::FillAndKill, 50};
    engine::Order order3{3, 30, engine::Side::Buy, engine::OrderType::FillOrKill, 75};

    engine::Order* order_ptr1 = pool.Allocate(order1);
    engine::Order* order_ptr2 = pool.Allocate(order2);
    engine::Order* order_ptr3 = pool.Allocate(order3);

    EXPECT_NE(order_ptr1, nullptr);
    EXPECT_NE(order_ptr2, nullptr);
    EXPECT_EQ(order_ptr3, nullptr);
}

TEST(PoolTest, ResetPool) {
    engine::Pool pool;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    engine::Order* order_ptr1 = pool.Allocate(order1);
    pool.Deallocate(order_ptr1);

    pool.Reset();

    engine::Order order2{2, 20, engine::Side::Sell, engine::OrderType::FillAndKill, 50};
    engine::Order* order_ptr2 = pool.Allocate(order2);

    EXPECT_EQ(order_ptr1, order_ptr2);
}

TEST(PoolTest, MoveConstructor) {
    engine::Pool pool1;
    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    pool1.Allocate(order1);

    engine::Pool pool2(std::move(pool1));

    EXPECT_EQ(pool1.AcquireSlot(), nullptr);
    EXPECT_NE(pool2.AcquireSlot(), nullptr);
}

TEST(PoolTest, MoveAssignment) {
    engine::Pool pool1(16);
    engine::Pool pool2(8);

    engine::Order order1{1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100};
    engine::Order* ptr1 = pool1.Allocate(order1);
    ASSERT_NE(ptr1, nullptr);

    pool2 = std::move(pool1);
    EXPECT_EQ(pool1.AcquireSlot(), nullptr);
    EXPECT_NE(pool2.AcquireSlot(), nullptr);
    pool2.Deallocate(ptr1);
}