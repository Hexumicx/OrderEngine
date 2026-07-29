#pragma once
#include <vector>

#include "common.hpp"

namespace engine {

struct Trade {
    OrderId bid_order_id;
    OrderId ask_order_id;
    Price price;
    Quantity quantity;
};

using Trades = std::vector<Trade>;

}  // namespace engine