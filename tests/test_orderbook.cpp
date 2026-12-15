#include <gtest/gtest.h>

#include "core/orderbook.hpp"

TEST(OrderBookTest, AddBuyOrder) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    auto out = book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
}

TEST(OrderBookTest, AddSellOrder) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    auto out = book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
}

TEST(OrderBookTest, FIFOOrderMatch) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(2, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.AddOrder(3, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
    EXPECT_EQ(trades.size(), 1);
    auto trade = trades[0];
    EXPECT_EQ(trade.ask_order_id, 1);
}

TEST(OrderBookTest, outSuccess) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.AddOrder(2, 8, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
    EXPECT_EQ(trades.size(), 1);
    auto trade = trades[0];
    EXPECT_EQ(trade.quantity, 100);
    EXPECT_EQ(trade.price, 10);
    EXPECT_EQ(trade.bid_order_id, 1);
    EXPECT_EQ(trade.ask_order_id, 2);
}

TEST(OrderBookTest, ErrorOnSameID) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_FALSE(out.has_value());
}

TEST(OrderBookTest, CancelOrderSuccess) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    book.CancelOrder(1);
    auto out = book.AddOrder(2, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    EXPECT_TRUE(out.has_value());
    EXPECT_EQ(trades.size(), 0);
}

TEST(OrderBookTest, CancelOrderFailure) {
    engine::OrderBook book(1, 100);
    EXPECT_FALSE(book.CancelOrder(1));
}

TEST(OrderBookTest, ModifyOrderSuccess) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    book.AddOrder(2, 11, engine::Side::Sell, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.ModifyOrder(1, 11, 100, trades);
    EXPECT_TRUE(out.has_value());
}

TEST(OrderBookTest, ModifyOrderNoExist) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 100, trades);
    auto out = book.ModifyOrder(2, 11, 100, trades);
    EXPECT_FALSE(out.has_value());
}

TEST(OrderBookTest, AddOrderNoQuantity) {
    engine::OrderBook book;
    engine::Trades trades;
    trades.reserve(64);
    auto out = book.AddOrder(1, 10, engine::Side::Buy, engine::OrderType::GoodTillCancel, 0, trades);
    EXPECT_FALSE(out.has_value());
}