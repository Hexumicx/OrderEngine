#pragma once
#include <string>

enum class Side: uint8_t {
    BUY,
    SELL
};

struct Order{
    int order_id;
    uint64_t price;
    float timestamp;
    int quantity;
    Side side;
    
    Order(int id, int p, float time, int qty, Side s)
        : order_id(id), price(p), timestamp(time), quantity(qty), side(s) {}
};
