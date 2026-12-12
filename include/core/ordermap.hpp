#pragma once

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

#include "order.hpp"

namespace engine {
struct Slot {
    OrderId key = 0;
    Order* value = nullptr;
};

class OrderMap {
   public:
    explicit OrderMap(std::size_t capacity = 262'144)
        : size_(0),
          capacity_(std::bit_ceil(std::max<size_t>(capacity, 1024))),
          mask_(capacity_ - 1),
          shift_(64 - std::countr_zero(capacity_)),
          slots_(capacity_) {}

    Order* Find(OrderId key) const noexcept {
        size_t idx = Hash(key);
        while (slots_[idx].value != nullptr) {
            if (slots_[idx].key == key) return slots_[idx].value;
            idx = (idx + 1) & mask_;
        }
        return nullptr;
    }

    bool Contains(OrderId key) const noexcept { return Find(key) != nullptr; }

    bool Insert(OrderId key, Order* value) {
        assert(value != nullptr);
        if (size_ * 2 >= capacity_) ReHash();

        size_t idx = Hash(key);
        while (slots_[idx].value != nullptr) {
            if (slots_[idx].key == key) return false;
            idx = (idx + 1) & mask_;
        }
        slots_[idx].key = key;
        slots_[idx].value = value;
        size_++;
        return true;
    }

    Order* Erase(OrderId key) noexcept {
        size_t idx = Hash(key);
        while (slots_[idx].value != nullptr) {
            if (slots_[idx].key == key) break;
            idx = (idx + 1) & mask_;
        }
        Order* removed = slots_[idx].value;
        if (removed == nullptr) return nullptr;
        size_t hole = idx;
        size_t cur = (hole + 1) & mask_;
        while (slots_[cur].value != nullptr) {
            size_t home = Hash(slots_[cur].key);
            size_t dist_hole = (hole - home) & mask_;
            size_t dist_cur = (cur - home) & mask_;
            if (dist_hole < dist_cur) {
                slots_[hole] = slots_[cur];
                hole = cur;
            }
            cur = (cur + 1) & mask_;
        }
        slots_[hole].key = 0;
        slots_[hole].value = nullptr;
        size_--;
        return removed;
    }

    inline size_t Size() const noexcept { return size_; }

    inline bool Empty() const noexcept { return size_ == 0; }

    inline void Clear() noexcept {
        std::fill(slots_.begin(), slots_.end(), Slot{});
        size_ = 0;
    }

   private:
    inline std::size_t Hash(OrderId key) const noexcept {
        key ^= key >> shift_;
        return (key * 11400714819323198485ULL) >> shift_;
    }
    void ReHash() {
        std::vector<Slot> n_slots(capacity_ << 1);

        capacity_ <<= 1;
        mask_ = capacity_ - 1;
        shift_--;

        for (Slot& slot : slots_) {
            if (slot.value == nullptr) continue;

            size_t idx = Hash(slot.key);
            while (n_slots[idx].value != nullptr) {
                idx = (idx + 1) & mask_;
            }
            n_slots[idx] = slot;
        }

        slots_ = std::move(n_slots);
    }

    std::size_t size_;
    std::size_t capacity_;
    std::size_t mask_;
    std::size_t shift_;
    std::vector<Slot> slots_;
};
}  // namespace engine