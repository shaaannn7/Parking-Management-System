#include "LinkedList.hpp"

#include <utility>

namespace pms {

// -------------------- SlotLinkedList --------------------

SlotLinkedList::~SlotLinkedList() noexcept {
    clear();
}

SlotLinkedList::SlotLinkedList(SlotLinkedList&& other) noexcept
    : head_(other.head_), tail_(other.tail_), size_(other.size_) {
    other.head_ = nullptr;
    other.tail_ = nullptr;
    other.size_ = 0;
}

SlotLinkedList& SlotLinkedList::operator=(SlotLinkedList&& other) noexcept {
    if (this != &other) {
        clear();
        head_ = other.head_;
        tail_ = other.tail_;
        size_ = other.size_;
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

void SlotLinkedList::clear() noexcept {
    SlotNode* curr = head_;
    while (curr != nullptr) {
        SlotNode* nextNode = curr->next;
        delete curr;
        curr = nextNode;
    }
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

bool SlotLinkedList::addSlot(std::string_view slotId,
                             VehicleType allowedType,
                             SlotStatus initialStatus) {
    if (slotId.empty() || findBySlotId(slotId) != nullptr) {
        return false;
    }

    auto* node = new SlotNode{};
    node->slotId = std::string(slotId);
    node->allowedType = allowedType;
    node->status = initialStatus;
    node->next = nullptr;

    if (head_ == nullptr) {
        head_ = node;
        tail_ = node;
    } else {
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
    return true;
}

bool SlotLinkedList::removeSlot(std::string_view slotId) {
    SlotNode* prev = nullptr;
    SlotNode* curr = head_;

    while (curr != nullptr) {
        if (curr->slotId == slotId) {
            if (curr->status == SlotStatus::Occupied) {
                return false;
            }
            if (prev == nullptr) {
                head_ = curr->next;
            } else {
                prev->next = curr->next;
            }
            if (curr == tail_) {
                tail_ = prev;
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

bool SlotLinkedList::setMaintenance(std::string_view slotId, bool unavailable) {
    SlotNode* node = findBySlotId(slotId);
    if (node == nullptr || node->status == SlotStatus::Occupied) {
        return false;
    }
    node->status = unavailable ? SlotStatus::Unavailable : SlotStatus::Free;
    return true;
}

SlotNode* SlotLinkedList::findBySlotId(std::string_view slotId) noexcept {
    SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->slotId == slotId) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

const SlotNode* SlotLinkedList::findBySlotId(std::string_view slotId) const noexcept {
    const SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->slotId == slotId) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

SlotNode* SlotLinkedList::findFirstFreeSlot(VehicleType type) noexcept {
    SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->status == SlotStatus::Free && curr->allowedType == type) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

SlotNode* SlotLinkedList::findByVehicleNumber(std::string_view normalizedPlate) noexcept {
    SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->status == SlotStatus::Occupied &&
            curr->parkedVehicle.vehicleNumber == normalizedPlate) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

const SlotNode* SlotLinkedList::findByVehicleNumber(std::string_view normalizedPlate) const noexcept {
    const SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->status == SlotStatus::Occupied &&
            curr->parkedVehicle.vehicleNumber == normalizedPlate) {
            return curr;
        }
        curr = curr->next;
    }
    return nullptr;
}

SlotNode* SlotLinkedList::splitSlotList(SlotNode* head) {
    SlotNode* slow = head;
    SlotNode* fast = head->next;
    while (fast != nullptr && fast->next != nullptr) {
        slow = slow->next;
        fast = fast->next->next;
    }
    SlotNode* secondHalf = slow->next;
    slow->next = nullptr;
    return secondHalf;
}

SlotNode* SlotLinkedList::mergeSortedSlots(SlotNode* a, SlotNode* b) {
    if (a == nullptr) return b;
    if (b == nullptr) return a;

    SlotNode dummy;
    SlotNode* tail = &dummy;
    while (a != nullptr && b != nullptr) {
        if (a->slotId <= b->slotId) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != nullptr) ? a : b;
    return dummy.next;
}

SlotNode* SlotLinkedList::mergeSortSlots(SlotNode* head) {
    if (head == nullptr || head->next == nullptr) {
        return head;
    }
    SlotNode* secondHalf = splitSlotList(head);
    SlotNode* left = mergeSortSlots(head);
    SlotNode* right = mergeSortSlots(secondHalf);
    return mergeSortedSlots(left, right);
}

void SlotLinkedList::sortSlotsById() {
    head_ = mergeSortSlots(head_);
    tail_ = head_;
    if (tail_ != nullptr) {
        while (tail_->next != nullptr) {
            tail_ = tail_->next;
        }
    }
}

std::vector<VehicleRecord> SlotLinkedList::extractActiveVehicles() const {
    std::vector<VehicleRecord> records;
    const SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->status == SlotStatus::Occupied) {
            records.push_back(curr->parkedVehicle);
        }
        curr = curr->next;
    }
    return records;
}

std::size_t SlotLinkedList::countByStatus(SlotStatus status) const noexcept {
    std::size_t count = 0;
    const SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->status == status) {
            ++count;
        }
        curr = curr->next;
    }
    return count;
}

std::size_t SlotLinkedList::countFreeByType(VehicleType type) const noexcept {
    std::size_t count = 0;
    const SlotNode* curr = head_;
    while (curr != nullptr) {
        if (curr->status == SlotStatus::Free && curr->allowedType == type) {
            ++count;
        }
        curr = curr->next;
    }
    return count;
}

// -------------------- SessionLinkedList --------------------

SessionLinkedList::~SessionLinkedList() noexcept {
    clear();
}

SessionLinkedList::SessionLinkedList(SessionLinkedList&& other) noexcept
    : head_(other.head_), tail_(other.tail_), size_(other.size_) {
    other.head_ = nullptr;
    other.tail_ = nullptr;
    other.size_ = 0;
}

SessionLinkedList& SessionLinkedList::operator=(SessionLinkedList&& other) noexcept {
    if (this != &other) {
        clear();
        head_ = other.head_;
        tail_ = other.tail_;
        size_ = other.size_;
        other.head_ = nullptr;
        other.tail_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

void SessionLinkedList::clear() noexcept {
    SessionNode* curr = head_;
    while (curr != nullptr) {
        SessionNode* nextNode = curr->next;
        delete curr;
        curr = nextNode;
    }
    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

void SessionLinkedList::append(const SessionRecord& rec) {
    auto* node = new SessionNode{rec, nullptr};
    if (head_ == nullptr) {
        head_ = node;
        tail_ = node;
    } else {
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
}

SessionNode* SessionLinkedList::splitSessionList(SessionNode* head) {
    SessionNode* slow = head;
    SessionNode* fast = head->next;
    while (fast != nullptr && fast->next != nullptr) {
        slow = slow->next;
        fast = fast->next->next;
    }
    SessionNode* secondHalf = slow->next;
    slow->next = nullptr;
    return secondHalf;
}

template <typename Compare>
SessionNode* SessionLinkedList::mergeSortedSessions(SessionNode* a,
                                                    SessionNode* b,
                                                    Compare comp) {
    SessionNode dummy;
    SessionNode* tail = &dummy;
    while (a != nullptr && b != nullptr) {
        if (comp(a->record, b->record)) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != nullptr) ? a : b;
    return dummy.next;
}

template <typename Compare>
SessionNode* SessionLinkedList::mergeSortSessions(SessionNode* head, Compare comp) {
    if (head == nullptr || head->next == nullptr) {
        return head;
    }
    SessionNode* secondHalf = splitSessionList(head);
    SessionNode* left = mergeSortSessions(head, comp);
    SessionNode* right = mergeSortSessions(secondHalf, comp);
    return mergeSortedSessions(left, right, comp);
}

void SessionLinkedList::sortByFee(bool descending) {
    head_ = mergeSortSessions(head_, [descending](const SessionRecord& a, const SessionRecord& b) {
        if (a.feeAmount == b.feeAmount) {
            return a.sessionId < b.sessionId;
        }
        return descending ? (a.feeAmount > b.feeAmount) : (a.feeAmount < b.feeAmount);
    });
    tail_ = head_;
    if (tail_ != nullptr) {
        while (tail_->next != nullptr) {
            tail_ = tail_->next;
        }
    }
}

void SessionLinkedList::sortBySessionId(bool ascending) {
    head_ = mergeSortSessions(head_, [ascending](const SessionRecord& a, const SessionRecord& b) {
        return ascending ? (a.sessionId < b.sessionId) : (a.sessionId > b.sessionId);
    });
    tail_ = head_;
    if (tail_ != nullptr) {
        while (tail_->next != nullptr) {
            tail_ = tail_->next;
        }
    }
}

std::vector<SessionRecord> SessionLinkedList::toVector() const {
    std::vector<SessionRecord> out;
    out.reserve(size_);
    const SessionNode* curr = head_;
    while (curr != nullptr) {
        out.push_back(curr->record);
        curr = curr->next;
    }
    return out;
}

double SessionLinkedList::totalRevenue() const noexcept {
    double sum = 0.0;
    const SessionNode* curr = head_;
    while (curr != nullptr) {
        sum += curr->record.feeAmount;
        curr = curr->next;
    }
    return sum;
}

} // namespace pms
