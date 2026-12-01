#ifndef LINKED_LIST_HPP
#define LINKED_LIST_HPP

#include "Models.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace pms {

/// Node in the parking slot singly linked list.
struct SlotNode {
    std::string slotId;
    VehicleType allowedType{VehicleType::FourWheeler};
    SlotStatus status{SlotStatus::Free};
    VehicleRecord parkedVehicle;
    SlotNode* next{nullptr};
};

/// Singly linked list managing dynamic parking slots and active occupants.
class SlotLinkedList {
public:
    SlotLinkedList() = default;
    ~SlotLinkedList() noexcept;

    SlotLinkedList(const SlotLinkedList&) = delete;
    SlotLinkedList& operator=(const SlotLinkedList&) = delete;
    SlotLinkedList(SlotLinkedList&& other) noexcept;
    SlotLinkedList& operator=(SlotLinkedList&& other) noexcept;

    /// Inserts a new parking slot at the tail. Returns false if slotId already exists.
    bool addSlot(std::string_view slotId,
                 VehicleType allowedType,
                 SlotStatus initialStatus = SlotStatus::Free);

    /// Removes a slot by ID. Fails if slot does not exist or is currently OCCUPIED.
    bool removeSlot(std::string_view slotId);

    /// Sets slot to UNAVAILABLE (maintenance) or FREE. Fails if OCCUPIED or missing.
    bool setMaintenance(std::string_view slotId, bool unavailable);

    /// Linear search for a slot node by its slotId.
    SlotNode* findBySlotId(std::string_view slotId) noexcept;
    const SlotNode* findBySlotId(std::string_view slotId) const noexcept;

    /// Linear search for the first FREE slot matching the given vehicle type.
    SlotNode* findFirstFreeSlot(VehicleType type) noexcept;

    /// Linear search for an OCCUPIED slot holding the given vehicle number.
    SlotNode* findByVehicleNumber(std::string_view normalizedPlate) noexcept;
    const SlotNode* findByVehicleNumber(std::string_view normalizedPlate) const noexcept;

    /// Sorts the slot linked list in-place by slotId using Merge Sort (O(n log n)).
    void sortSlotsById();

    /// Returns a snapshot vector of all active parked vehicles.
    std::vector<VehicleRecord> extractActiveVehicles() const;

    /// Removes all nodes and frees memory.
    void clear() noexcept;

    std::size_t size() const noexcept { return size_; }
    std::size_t countByStatus(SlotStatus status) const noexcept;
    std::size_t countFreeByType(VehicleType type) const noexcept;
    const SlotNode* head() const noexcept { return head_; }

private:
    SlotNode* head_{nullptr};
    SlotNode* tail_{nullptr};
    std::size_t size_{0};

    static SlotNode* mergeSortSlots(SlotNode* head);
    static SlotNode* splitSlotList(SlotNode* head);
    static SlotNode* mergeSortedSlots(SlotNode* a, SlotNode* b);
};

/// Node in the completed parking session singly linked list.
struct SessionNode {
    SessionRecord record;
    SessionNode* next{nullptr};
};

/// Singly linked list storing completed exit and fee records.
class SessionLinkedList {
public:
    SessionLinkedList() = default;
    ~SessionLinkedList() noexcept;

    SessionLinkedList(const SessionLinkedList&) = delete;
    SessionLinkedList& operator=(const SessionLinkedList&) = delete;
    SessionLinkedList(SessionLinkedList&& other) noexcept;
    SessionLinkedList& operator=(SessionLinkedList&& other) noexcept;

    /// Appends a completed session record at the tail in O(1).
    void append(const SessionRecord& rec);

    /// In-place Merge Sort on linked list nodes by feeAmount.
    void sortByFee(bool descending = true);

    /// In-place Merge Sort on linked list nodes by sessionId.
    void sortBySessionId(bool ascending = true);

    /// Exports completed sessions into a vector for display or secondary queries.
    std::vector<SessionRecord> toVector() const;

    /// Removes all nodes and frees memory.
    void clear() noexcept;

    std::size_t size() const noexcept { return size_; }
    double totalRevenue() const noexcept;
    const SessionNode* head() const noexcept { return head_; }

private:
    SessionNode* head_{nullptr};
    SessionNode* tail_{nullptr};
    std::size_t size_{0};

    template <typename Compare>
    static SessionNode* mergeSortSessions(SessionNode* head, Compare comp);
    static SessionNode* splitSessionList(SessionNode* head);
    template <typename Compare>
    static SessionNode* mergeSortedSessions(SessionNode* a, SessionNode* b, Compare comp);
};

} // namespace pms

#endif // LINKED_LIST_HPP
