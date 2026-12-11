#include <gtest/gtest.h>

#include "core/orderbook.hpp"

TEST(OrderBookTest, AddBuyOrder) {
    engine::OrderBook book;
    auto trades = book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100);
    EXPECT_TRUE(trades.has_value());
    EXPECT_TRUE(trades.value().empty());
}

TEST(OrderBookTest, AddSellOrder) {
    engine::OrderBook book;
    auto trades = book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100);
    EXPECT_TRUE(trades.has_value());
    EXPECT_TRUE(trades.value().empty());
}

TEST(OrderBookTest, TradesSuccess) {
    engine::OrderBook book;
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100);
    auto trades = book.AddOrder(2, 8, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100);
    EXPECT_TRUE(trades.has_value());
    EXPECT_TRUE(trades.value().size() == 1);
    auto trade = trades.value()[0];
    EXPECT_TRUE(trade.quantity == 100);
    EXPECT_TRUE(trade.price == 10);
    EXPECT_TRUE(trade.bid_order_id == 1);
    EXPECT_TRUE(trade.ask_order_id == 2);
}

TEST(OrderBookTest, ErrorOnSameID) {
    engine::OrderBook book;
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100);
    auto trade = book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100);
    EXPECT_FALSE(trade.has_value());
}

TEST(OrderBookTest, CancelOrderSuccess) {
    engine::OrderBook book;
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100);
    book.CancelOrder(1);
    auto trades = book.AddOrder(2, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100);
    EXPECT_TRUE(trades.has_value());
    EXPECT_TRUE(trades.value().empty());
}

TEST(OrderBookTest, CancelOrderFailure) {
    engine::OrderBook book;
    EXPECT_FALSE(book.CancelOrder(1));
}

TEST(OrderBookTest, ModifyOrderSuccess) {
    engine::OrderBook book;
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100);
    book.AddOrder(2, 11, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100);
    auto trades = book.ModifyOrder(1, 11, 100);
    EXPECT_TRUE(trades.has_value());
    EXPECT_TRUE(trades.value().size() == 1);
}

TEST(OrderBookTest, ModifyOrderNoExist) {
    engine::OrderBook book;
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100);
    auto trades = book.ModifyOrder(2, 11, 100);
    EXPECT_FALSE(trades.has_value());
}