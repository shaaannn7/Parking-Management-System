#ifndef STACK_HPP
#define STACK_HPP

#include "Models.hpp"

#include <cstddef>
#include <vector>

namespace pms {

/// Node for the custom linked-list LIFO stack.
struct StackNode {
    ActionRecord data;
    StackNode* next{nullptr};
};

/// LIFO Stack tracking recent parking operations (newest action on top).
class HistoryStack {
public:
    HistoryStack() = default;
    ~HistoryStack() noexcept;

    HistoryStack(const HistoryStack&) = delete;
    HistoryStack& operator=(const HistoryStack&) = delete;
    HistoryStack(HistoryStack&& other) noexcept;
    HistoryStack& operator=(HistoryStack&& other) noexcept;

    /// Pushes a new action record onto the top of the stack in O(1).
    void push(const ActionRecord& action);

    /// Pops the top action record into `out`. Returns false if stack is empty.
    bool pop(ActionRecord& out);

    /// Copies the top action record without removing it. Returns false if empty.
    bool peek(ActionRecord& out) const;

    /// Checks whether the stack has no elements.
    bool isEmpty() const noexcept { return top_ == nullptr; }

    /// Returns current number of actions stored in the stack.
    std::size_t size() const noexcept { return size_; }

    /// Exports stack contents from top (newest) to bottom (oldest).
    std::vector<ActionRecord> toVector() const;

    /// Frees all nodes in the stack.
    void clear() noexcept;

private:
    StackNode* top_{nullptr};
    std::size_t size_{0};
};

} // namespace pms

#endif // STACK_HPP
