#include <iostream>
#include <string>

#include "engine.cpp"

void assert_true(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "Assertion failed: " << message << std::endl;
        std::exit(EXIT_FAILURE);
    } else {
        std::cout << "Assertion passed: " << message << std::endl;
    }
}

void test_full_match_buy_order() {
    Engine engine;
    Order buy_order(1, 100, 1.0f, 10, Side::BUY);
    Order sell_order(2, 100, 0.5f, 10, Side::SELL);

    engine.match_order(sell_order);
    engine.match_order(buy_order);

    // After matching, both orders should be fully matched
    assert_true(engine.asks.empty(), "Asks should be empty after full match");
    assert_true(engine.bids.empty(), "Bids should be empty after full match");
}

void test_partial_match_sell_order() {
    Engine engine;
    Order buy_order(1, 100, 1.0f, 5, Side::BUY);
    Order sell_order(2, 100, 0.5f, 10, Side::SELL);

    engine.match_order(buy_order);
    engine.match_order(sell_order);

    // After matching, buy order should be fully matched, sell order should have remaining quantity
    assert_true(engine.bids.empty(), "Bids should be empty after partial match");
    assert_true(!engine.asks.empty(), "Asks should not be empty after partial match");
    assert_true(engine.asks[100].front().quantity == 5, "Remaining ask quantity should be 5");
}

int main() {
    test_full_match_buy_order();
    test_partial_match_sell_order();
    return 0;
}