#ifndef PARKING_SYSTEM_HPP
#define PARKING_SYSTEM_HPP

#include "LinkedList.hpp"
#include "Models.hpp"
#include "Queue.hpp"
#include "SearchSort.hpp"
#include "Stack.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace pms {

struct EntryResult {
    enum class Outcome {
        Parked,
        Waitlisted,
        RejectedInvalid,
        RejectedDuplicate,
        RejectedNoQueue
    };

    Outcome outcome{Outcome::RejectedInvalid};
    std::string slotId;
    int sessionId{0};
    int queuePosition{0};
    std::string message;
};

struct ExitResult {
    bool success{false};
    SessionRecord receipt;
    std::size_t searchComparisons{0};
    bool promotedFromQueue{false};
    std::string promotedVehicle;
    int promotedSessionId{0};
    std::string message;
};

struct UndoResult {
    bool success{false};
    std::string message;
};

struct VehicleLookupResult {
    bool foundActive{false};
    bool foundInQueue{false};
    VehicleRecord activeRecord;
    int queuePosition{0};
    VehicleType queueType{VehicleType::FourWheeler};
    SearchStats activeSearchStats;
    std::vector<SessionRecord> pastSessions;
    std::size_t pastComparisons{0};
};

struct LotSummary {
    std::size_t totalSlots{0};
    std::size_t freeSlots{0};
    std::size_t occupiedSlots{0};
    std::size_t unavailableSlots{0};
    std::size_t free2W{0};
    std::size_t free4W{0};
    std::size_t waiting2W{0};
    std::size_t waiting4W{0};
    std::size_t historyCount{0};
    std::size_t completedCount{0};
    double totalRevenue{0.0};
};

/// Core application service coordinating Linked Lists, Queues, Stack, Searching, and Sorting.
class ParkingSystem {
public:
    ParkingSystem();

    /// Resets the lot to a clean 6-slot configuration (S-01..S-03 2W, S-04..S-06 4W).
    void resetToDefaultLot();

    /// Populates realistic sample vehicles, waiting queue, and past sessions for quick demo.
    void loadDemoScenario();

    // --- Driver & Attendant Operations ---
    EntryResult enterVehicle(std::string_view rawPlate,
                             std::string_view ownerName,
                             VehicleType type,
                             bool enqueueIfFull = true,
                             std::time_t entryTimeOverride = 0);

    ExitResult exitVehicle(std::string_view rawPlate,
                           std::time_t exitTimeOverride = 0);

    bool cancelWaitingVehicle(std::string_view rawPlate);

    /// Pops and reverts the latest reversible ENTRY or WAITLISTED action from the Stack.
    UndoResult undoLastEntry();

    // --- Admin Slot Operations (Linked List) ---
    bool addSlot(std::string_view rawSlotId, VehicleType type, std::string& msgOut);
    bool removeSlot(std::string_view rawSlotId, std::string& msgOut);
    bool setSlotMaintenance(std::string_view rawSlotId, bool unavailable, std::string& msgOut);

    // --- Searching & Sorting Views ---
    VehicleLookupResult searchVehicle(std::string_view rawPlate) const;
    const SlotNode* searchSlotById(std::string_view rawSlotId) const;
    SearchStats searchCompletedBySessionId(int sessionId, SessionRecord& outRecord) const;

    std::vector<VehicleRecord> getSortedActiveVehicles(ActiveSortKey key, SortStats& statsOut) const;
    std::vector<SessionRecord> getSortedCompletedSessions(SessionSortKey key, SortStats& statsOut) const;

    /// Demonstrates in-place Merge Sort directly on the SessionLinkedList.
    std::vector<SessionRecord> sortCompletedListInPlaceByFee(bool descending = true);

    // --- Inspection & Summary ---
    LotSummary getSummary() const noexcept;
    const SlotLinkedList& slots() const noexcept { return slots_; }
    const WaitingQueue& queue2W() const noexcept { return queue2W_; }
    const WaitingQueue& queue4W() const noexcept { return queue4W_; }
    const HistoryStack& history() const noexcept { return history_; }
    const SessionLinkedList& completedSessions() const noexcept { return completedSessions_; }

    // --- Optional Local Storage ---
    bool saveToFile(std::string_view path) const;
    bool loadFromFile(std::string_view path);

private:
    SlotLinkedList slots_;
    WaitingQueue queue2W_;
    WaitingQueue queue4W_;
    HistoryStack history_;
    SessionLinkedList completedSessions_;
    int nextSessionId_{101};

    WaitingQueue& queueFor(VehicleType type) noexcept;
    const WaitingQueue& queueFor(VehicleType type) const noexcept;
    bool isVehicleActiveOrWaiting(std::string_view normalizedPlate) const noexcept;
    void pushAction(std::string_view type,
                    std::string_view plate,
                    std::string_view slotId,
                    std::string_view details,
                    std::time_t ts = 0);
};

} // namespace pms

#endif // PARKING_SYSTEM_HPP
