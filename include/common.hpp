#pragma once

#include <cstdint>

namespace engine {

enum class OrderType {
    GoodTillCancel,
    FillAndKill,
    FillOrKill,
};

enum class Side {
    Buy,
    Sell,
};

using OrderId = uint64_t;
using Price = uint32_t;
using Quantity = uint32_t;

}  // namespace engine