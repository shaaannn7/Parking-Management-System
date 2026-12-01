#include "Queue.hpp"

namespace pms {

WaitingQueue::~WaitingQueue() noexcept {
    clear();
}

WaitingQueue::WaitingQueue(WaitingQueue&& other) noexcept
    : front_(other.front_), rear_(other.rear_), size_(other.size_) {
    other.front_ = nullptr;
    other.rear_ = nullptr;
    other.size_ = 0;
}

WaitingQueue& WaitingQueue::operator=(WaitingQueue&& other) noexcept {
    if (this != &other) {
        clear();
        front_ = other.front_;
        rear_ = other.rear_;
        size_ = other.size_;
        other.front_ = nullptr;
        other.rear_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

void WaitingQueue::clear() noexcept {
    QueueNode* curr = front_;
    while (curr != nullptr) {
        QueueNode* nextNode = curr->next;
        delete curr;
        curr = nextNode;
    }
    front_ = nullptr;
    rear_ = nullptr;
    size_ = 0;
}

void WaitingQueue::enqueue(const WaitEntry& entry) {
    auto* node = new QueueNode{entry, nullptr};
    if (rear_ == nullptr) {
        front_ = node;
        rear_ = node;
    } else {
        rear_->next = node;
        rear_ = node;
    }
    ++size_;
}

bool WaitingQueue::dequeue(WaitEntry& out) {
    if (front_ == nullptr) {
        return false;
    }
    QueueNode* temp = front_;
    out = temp->data;
    front_ = front_->next;
    if (front_ == nullptr) {
        rear_ = nullptr;
    }
    delete temp;
    --size_;
    return true;
}

bool WaitingQueue::peekFront(WaitEntry& out) const {
    if (front_ == nullptr) {
        return false;
    }
    out = front_->data;
    return true;
}

bool WaitingQueue::containsVehicle(std::string_view normalizedPlate) const noexcept {
    return findPosition(normalizedPlate) != -1;
}

int WaitingQueue::findPosition(std::string_view normalizedPlate) const noexcept {
    int pos = 1;
    const QueueNode* curr = front_;
    while (curr != nullptr) {
        if (curr->data.vehicleNumber == normalizedPlate) {
            return pos;
        }
        curr = curr->next;
        ++pos;
    }
    return -1;
}

bool WaitingQueue::removeByVehicle(std::string_view normalizedPlate, WaitEntry& removed) {
    QueueNode* prev = nullptr;
    QueueNode* curr = front_;

    while (curr != nullptr) {
        if (curr->data.vehicleNumber == normalizedPlate) {
            removed = curr->data;
            if (prev == nullptr) {
                front_ = curr->next;
            } else {
                prev->next = curr->next;
            }
            if (curr == rear_) {
                rear_ = prev;
            }
            delete curr;
            --size_;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

std::vector<WaitEntry> WaitingQueue::toVector() const {
    std::vector<WaitEntry> out;
    out.reserve(size_);
    const QueueNode* curr = front_;
    while (curr != nullptr) {
        out.push_back(curr->data);
        curr = curr->next;
    }
    return out;
}

} // namespace pms
