#pragma once

#include <sys/mman.h>

#include <cassert>
#include <memory>
#include <new>
#include <utility>

#include "core/order.hpp"

namespace engine {

union PoolItem {
    engine::Order data;
    PoolItem* next_free;
};

class Pool {
   public:
    Pool(size_t size = 1'000'000) : size_(size) {
        assert(size > 0);
        size_t bytes = size * sizeof(PoolItem);
        void* ptr = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (ptr == MAP_FAILED) throw std::bad_alloc();

#ifdef __linux__
        madvise(ptr, bytes, MADV_HUGEPAGE);
#endif
        auto* raw = static_cast<char*>(ptr);
        for (size_t offset = 0; offset < bytes; offset += 4096) {
            raw[offset] = 0;
        }
        pool_memory_ = static_cast<PoolItem*>(ptr);

        head_free_ = nullptr;
        next_unused_ = 0;
    }
    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;
    Pool(Pool&& other) noexcept
        : size_(std::exchange(other.size_, 0)),
          next_unused_(std::exchange(other.next_unused_, 0)),
          pool_memory_(std::exchange(other.pool_memory_, nullptr)),
          head_free_(std::exchange(other.head_free_, nullptr)) {}

    Pool& operator=(Pool&& other) noexcept {
        if (this != &other) {
            if (pool_memory_ != nullptr) {
                munmap(pool_memory_, size_ * sizeof(PoolItem));
            }

            size_ = std::exchange(other.size_, 0);
            pool_memory_ = std::exchange(other.pool_memory_, nullptr);
            head_free_ = std::exchange(other.head_free_, nullptr);
            next_unused_ = std::exchange(other.next_unused_, 0);
        }
        return *this;
    }

    ~Pool() {
        if (pool_memory_ == nullptr) {
            return;
        }
        munmap(pool_memory_, size_ * sizeof(PoolItem));
    }

    PoolItem* AcquireSlot() noexcept {
        if (head_free_ != nullptr) {
            PoolItem* slot = head_free_;
            head_free_ = head_free_->next_free;
            return slot;
        }
        if (next_unused_ < size_) {
            return &pool_memory_[next_unused_++];
        }
        return nullptr;
    }

    Order* Allocate(const Order& order) noexcept {
        PoolItem* slot = AcquireSlot();
        if (slot == nullptr) [[unlikely]]
            return nullptr;
        return std::construct_at(&slot->data, order);
    }

    void Deallocate(Order* item) noexcept {
        assert(item != nullptr);
        std::destroy_at(item);
        PoolItem* slot = reinterpret_cast<PoolItem*>(item);
        slot->next_free = head_free_;
        head_free_ = slot;
    }

    void Reset() {
        head_free_ = nullptr;
        next_unused_ = 0;
    }

   private:
    size_t size_;
    size_t next_unused_;
    PoolItem* pool_memory_;
    PoolItem* head_free_;
};
}  // namespace engine
