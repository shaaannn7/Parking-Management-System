#include "Stack.hpp"

namespace pms {

HistoryStack::~HistoryStack() noexcept {
    clear();
}

HistoryStack::HistoryStack(HistoryStack&& other) noexcept
    : top_(other.top_), size_(other.size_) {
    other.top_ = nullptr;
    other.size_ = 0;
}

HistoryStack& HistoryStack::operator=(HistoryStack&& other) noexcept {
    if (this != &other) {
        clear();
        top_ = other.top_;
        size_ = other.size_;
        other.top_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

void HistoryStack::clear() noexcept {
    StackNode* curr = top_;
    while (curr != nullptr) {
        StackNode* nextNode = curr->next;
        delete curr;
        curr = nextNode;
    }
    top_ = nullptr;
    size_ = 0;
}

void HistoryStack::push(const ActionRecord& action) {
    auto* node = new StackNode{action, top_};
    top_ = node;
    ++size_;
}

bool HistoryStack::pop(ActionRecord& out) {
    if (top_ == nullptr) {
        return false;
    }
    StackNode* temp = top_;
    out = temp->data;
    top_ = top_->next;
    delete temp;
    --size_;
    return true;
}

bool HistoryStack::peek(ActionRecord& out) const {
    if (top_ == nullptr) {
        return false;
    }
    out = top_->data;
    return true;
}

std::vector<ActionRecord> HistoryStack::toVector() const {
    std::vector<ActionRecord> items;
    items.reserve(size_);
    const StackNode* curr = top_;
    while (curr != nullptr) {
        items.push_back(curr->data);
        curr = curr->next;
    }
    return items;
}

} // namespace pms
