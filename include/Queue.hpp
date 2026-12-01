#ifndef QUEUE_HPP
#define QUEUE_HPP

#include "Models.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace pms {

/// Node for the custom linked-list FIFO waiting queue.
struct QueueNode {
    WaitEntry data;
    QueueNode* next{nullptr};
};

/// FIFO Queue holding arriving vehicles when all compatible slots are occupied.
class WaitingQueue {
public:
    WaitingQueue() = default;
    ~WaitingQueue() noexcept;

    WaitingQueue(const WaitingQueue&) = delete;
    WaitingQueue& operator=(const WaitingQueue&) = delete;
    WaitingQueue(WaitingQueue&& other) noexcept;
    WaitingQueue& operator=(WaitingQueue&& other) noexcept;

    /// Adds a vehicle request to the rear of the queue in O(1).
    void enqueue(const WaitEntry& entry);

    /// Removes and returns the front vehicle request in O(1).
    bool dequeue(WaitEntry& out);

    /// Copies the front entry without removing it.
    bool peekFront(WaitEntry& out) const;

    /// Linear search checking if a normalized vehicle plate is currently waiting.
    bool containsVehicle(std::string_view normalizedPlate) const noexcept;

    /// Returns 1-based queue position for the plate, or -1 if not present.
    int findPosition(std::string_view normalizedPlate) const noexcept;

    /// Cancels/removes a specific waiting vehicle (e.g., driver leaves queue or undo).
    bool removeByVehicle(std::string_view normalizedPlate, WaitEntry& removed);

    /// Returns true if the queue is empty.
    bool isEmpty() const noexcept { return front_ == nullptr; }

    /// Returns current queue length.
    std::size_t size() const noexcept { return size_; }

    /// Exports queue items from front to rear.
    std::vector<WaitEntry> toVector() const;

    /// Frees all nodes in the queue.
    void clear() noexcept;

private:
    QueueNode* front_{nullptr};
    QueueNode* rear_{nullptr};
    std::size_t size_{0};
};

} // namespace pms

#endif // QUEUE_HPP
