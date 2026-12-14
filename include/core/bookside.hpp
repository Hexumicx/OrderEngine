#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "core/order.hpp"

namespace engine {

static constexpr size_t INVALID_IDX = std::numeric_limits<std::size_t>::max();

template <Side side>
class BookSide {
   public:
    explicit BookSide(size_t sz) : levels_(sz), active_bits_((sz + 63) / 64), best_idx_(INVALID_IDX) {}

    size_t NextActive(size_t idx) const noexcept {
        if constexpr (side == Side::Buy) {
            return idx == 0ULL ? INVALID_IDX : FindPrevBit(idx - 1);
        } else {
            return idx + 1 >= levels_.size() ? INVALID_IDX : FindNextBit(idx + 1);
        }
    }

    PriceLevel& Level(size_t idx) noexcept { return levels_[idx]; }

    const PriceLevel& Level(size_t idx) const noexcept { return levels_[idx]; }

    PriceLevel& BestLevel() noexcept { return levels_[best_idx_]; }

    void PopBestHead() noexcept {
        levels_[best_idx_].PopHead();
        if (levels_[best_idx_].Empty()) {
            DeactivateLevel(best_idx_);
        }
    }

    void AddOrder(size_t idx, Order* order) noexcept {
        bool was_empty = levels_[idx].Empty();
        levels_[idx].AddOrder(order);
        if (was_empty) ActivateLevel(idx);
    }

    void RemoveOrder(size_t idx, Order* order) noexcept {
        levels_[idx].RemoveOrder(order);
        if (levels_[idx].Empty()) {
            DeactivateLevel(idx);
        }
    }

    void Reset() noexcept {
        for (size_t i = 0; i < active_bits_.size(); i++) {
            uint64_t word = active_bits_[i];
            while (word != 0) {
                levels_[i * 64 + std::countr_zero(word)] = PriceLevel{};
                word &= word - 1;
            }

            active_bits_[i] = 0;
        }
        best_idx_ = INVALID_IDX;
    }

    size_t BestIdx() const noexcept { return best_idx_; }

    bool Empty() const noexcept { return best_idx_ == INVALID_IDX; }

   private:
    size_t FindPrevBit(size_t start_idx) const noexcept {
        size_t bucket = start_idx / 64;
        size_t bit = start_idx % 64;

        uint64_t word = active_bits_[bucket] & (~0ULL >> (63 - bit));
        if (word != 0) {
            return bucket * 64 + 63 - std::countl_zero(word);
        }

        while (bucket > 0) {
            bucket--;
            if (active_bits_[bucket] != 0) {
                return bucket * 64 + 63 - std::countl_zero(active_bits_[bucket]);
            }
        }
        return INVALID_IDX;
    }

    size_t FindNextBit(size_t start_idx) const noexcept {
        size_t bucket = start_idx / 64;
        size_t bit = start_idx % 64;

        uint64_t word = active_bits_[bucket] & (~0ULL << bit);
        if (word != 0) {
            return bucket * 64 + std::countr_zero(word);
        }

        for (bucket++; bucket < active_bits_.size(); bucket++) {
            if (active_bits_[bucket] != 0) {
                return bucket * 64 + std::countr_zero(active_bits_[bucket]);
            }
        }
        return INVALID_IDX;
    }

    void ActivateLevel(size_t idx) noexcept {
        active_bits_[idx / 64] |= (1ULL << (idx % 64));
        if constexpr (side == Side::Buy) {
            if (best_idx_ == INVALID_IDX || idx > best_idx_) best_idx_ = idx;
        } else {
            if (idx < best_idx_) best_idx_ = idx;
        }
    }

    void DeactivateLevel(size_t idx) noexcept {
        active_bits_[idx / 64] &= ~(1ULL << (idx % 64));
        if (idx == best_idx_) {
            best_idx_ = NextActive(best_idx_);
        }
    }

    std::vector<PriceLevel> levels_;
    std::vector<std::uint64_t> active_bits_;
    std::size_t best_idx_;
};

}  // namespace engine
