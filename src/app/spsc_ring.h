// A ring buffer with exactly one writer and one reader, without a lock.
//
// Between the thread that fetches audio from the rig and the audio thread of
// miniaudio. The audio thread must never wait: it takes what is there and
// fills the rest itself with silence.
#pragma once

#include <atomic>
#include <cstddef>
#include <vector>

namespace styxmtr::app {

template <typename T>
class SpscRing {
public:
    explicit SpscRing(std::size_t capacity) : buffer_(capacity + 1) {}

    std::size_t capacity() const { return buffer_.size() - 1; }

    // How much is readable right now - exact from the reader's point of view,
    // a lower bound for the free space from the writer's point of view.
    std::size_t size() const {
        const std::size_t head = head_.load(std::memory_order_acquire);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        return head >= tail ? head - tail : head + buffer_.size() - tail;
    }

    // Writer only. Writes as much as there is room for; the rest is dropped.
    std::size_t push(const T* data, std::size_t count) {
        const std::size_t n = buffer_.size();
        std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        const std::size_t free = (tail + n - head - 1) % n;
        const std::size_t take = count < free ? count : free;
        for (std::size_t i = 0; i < take; ++i) {
            buffer_[head] = data[i];
            head = head + 1 == n ? 0 : head + 1;
        }
        head_.store(head, std::memory_order_release);
        return take;
    }

    // Reader only. Reads at most `count` values, returns the number.
    std::size_t pop(T* out, std::size_t count) {
        const std::size_t n = buffer_.size();
        const std::size_t head = head_.load(std::memory_order_acquire);
        std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t avail = head >= tail ? head - tail : head + n - tail;
        const std::size_t take = count < avail ? count : avail;
        for (std::size_t i = 0; i < take; ++i) {
            out[i] = buffer_[tail];
            tail = tail + 1 == n ? 0 : tail + 1;
        }
        tail_.store(tail, std::memory_order_release);
        return take;
    }

    // Reader only: discard at most `count` values, returns the number.
    std::size_t skip(std::size_t count) {
        const std::size_t n = buffer_.size();
        const std::size_t head = head_.load(std::memory_order_acquire);
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t avail = head >= tail ? head - tail : head + n - tail;
        const std::size_t take = count < avail ? count : avail;
        tail_.store((tail + take) % n, std::memory_order_release);
        return take;
    }

    // Reader only: discard everything.
    void clear() { tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release); }

private:
    std::vector<T> buffer_;
    std::atomic<std::size_t> head_{0};
    std::atomic<std::size_t> tail_{0};
};

} // namespace styxmtr::app
