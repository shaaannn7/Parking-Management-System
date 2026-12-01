#include "ParkingSystem.hpp"

#include <fstream>
#include <sstream>

namespace pms {

namespace {

std::string sanitizeField(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        if (ch == '|' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }
    return out;
}

std::vector<std::string> splitPipeLine(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, '|')) {
        parts.push_back(item);
    }
    return parts;
}

} // namespace

ParkingSystem::ParkingSystem() {
    resetToDefaultLot();
}

WaitingQueue& ParkingSystem::queueFor(VehicleType type) noexcept {
    return (type == VehicleType::TwoWheeler) ? queue2W_ : queue4W_;
}

const WaitingQueue& ParkingSystem::queueFor(VehicleType type) const noexcept {
    return (type == VehicleType::TwoWheeler) ? queue2W_ : queue4W_;
}

void ParkingSystem::pushAction(std::string_view type,
                               std::string_view plate,
                               std::string_view slotId,
                               std::string_view details,
                               std::time_t ts) {
    const std::time_t now = (ts > 0) ? ts : std::time(nullptr);
    history_.push(ActionRecord{
        std::string(type),
        std::string(plate),
        std::string(slotId),
        std::string(details),
        now
    });
}

void ParkingSystem::resetToDefaultLot() {
    slots_.clear();
    queue2W_.clear();
    queue4W_.clear();
    history_.clear();
    completedSessions_.clear();
    nextSessionId_ = 101;

    // 3 Two-Wheeler slots + 3 Four-Wheeler slots for quick testing & queue demos
    slots_.addSlot("S-01", VehicleType::TwoWheeler);
    slots_.addSlot("S-02", VehicleType::TwoWheeler);
    slots_.addSlot("S-03", VehicleType::TwoWheeler);
    slots_.addSlot("S-04", VehicleType::FourWheeler);
    slots_.addSlot("S-05", VehicleType::FourWheeler);
    slots_.addSlot("S-06", VehicleType::FourWheeler);
}

void ParkingSystem::loadDemoScenario() {
    resetToDefaultLot();
    const std::time_t now = std::time(nullptr);

    // Park 2 two-wheelers, keep S-03 in maintenance so 2W lot is effectively full -> queue next 2W
    enterVehicle("RJ14BK1021", "Aarav Sharma", VehicleType::TwoWheeler, true, now - 7200);
    enterVehicle("RJ14BK4490", "Priya Verma", VehicleType::TwoWheeler, true, now - 3600);
    std::string dummyMsg;
    setSlotMaintenance("S-03", true, dummyMsg);
    enterVehicle("RJ14BK7788", "Kabir Mehta", VehicleType::TwoWheeler, true, now - 600); // Waitlisted in 2W Queue

    // Park 2 four-wheelers + 1 completed exit
    enterVehicle("RJ14AB1234", "Rohan Gupta", VehicleType::FourWheeler, true, now - 10800);
    enterVehicle("RJ14CD5678", "Neha Joshi", VehicleType::FourWheeler, true, now - 5400);
    enterVehicle("RJ14EF9012", "Vikram Singh", VehicleType::FourWheeler, true, now - 9000);
    exitVehicle("RJ14EF9012", now - 1800); // Completed 2h session (Rs 60)
}

bool ParkingSystem::isVehicleActiveOrWaiting(std::string_view normalizedPlate) const noexcept {
    if (slots_.findByVehicleNumber(normalizedPlate) != nullptr) {
        return true;
    }
    return queue2W_.containsVehicle(normalizedPlate) ||
           queue4W_.containsVehicle(normalizedPlate);
}

EntryResult ParkingSystem::enterVehicle(std::string_view rawPlate,
                                        std::string_view ownerName,
                                        VehicleType type,
                                        bool enqueueIfFull,
                                        std::time_t entryTimeOverride) {
    const std::string plate = normalizePlate(rawPlate);
    if (!isValidPlate(plate)) {
        return {EntryResult::Outcome::RejectedInvalid, "", 0, 0,
                "Invalid vehicle number. Use 4-15 alphanumeric characters (e.g., RJ14AB1234)."};
    }

    if (isVehicleActiveOrWaiting(plate)) {
        return {EntryResult::Outcome::RejectedDuplicate, "", 0, 0,
                "Rejected: Vehicle " + plate + " already has an active session or queue entry."};
    }

    const std::string cleanOwner = ownerName.empty() ? "Driver" : sanitizeField(ownerName);
    const std::time_t ts = (entryTimeOverride > 0) ? entryTimeOverride : std::time(nullptr);

    SlotNode* freeSlot = slots_.findFirstFreeSlot(type);
    if (freeSlot != nullptr) {
        const int sid = nextSessionId_++;
        freeSlot->status = SlotStatus::Occupied;
        freeSlot->parkedVehicle = VehicleRecord{
            sid,
            plate,
            cleanOwner,
            type,
            ts,
            freeSlot->slotId
        };

        pushAction("ENTRY", plate, freeSlot->slotId,
                   "Session #" + std::to_string(sid) + " assigned (" +
                       vehicleTypeToString(type) + ")",
                   ts);

        return {EntryResult::Outcome::Parked, freeSlot->slotId, sid, 0,
                "Parked " + plate + " in slot " + freeSlot->slotId +
                    " (Session #" + std::to_string(sid) + ")."};
    }

    if (!enqueueIfFull) {
        return {EntryResult::Outcome::RejectedNoQueue, "", 0, 0,
                "No free " + vehicleTypeToString(type) + " slot available."};
    }

    WaitingQueue& q = queueFor(type);
    q.enqueue(WaitEntry{plate, cleanOwner, type, ts});
    const int pos = static_cast<int>(q.size());

    pushAction("WAITLISTED", plate, "QUEUE-" + vehicleTypeToString(type),
               "Added to " + vehicleTypeToString(type) + " waiting queue at position #" +
                   std::to_string(pos),
               ts);

    return {EntryResult::Outcome::Waitlisted, "", 0, pos,
            "All " + vehicleTypeToString(type) + " slots are full. Added " + plate +
                " to FIFO Waiting Queue (Position #" + std::to_string(pos) + ")."};
}

ExitResult ParkingSystem::exitVehicle(std::string_view rawPlate,
                                      std::time_t exitTimeOverride) {
    const std::string plate = normalizePlate(rawPlate);
    if (plate.empty()) {
        return {false, {}, 0, false, "", 0, "Vehicle number cannot be empty."};
    }

    // Use Quick Sort + Binary Search to locate active session & demonstrate O(log n) lookup.
    std::vector<VehicleRecord> active = slots_.extractActiveVehicles();
    quickSortActiveVehicles(active, ActiveSortKey::VehicleNumber);
    const SearchStats bsearch = binarySearchVehicles(active, plate);

    if (!bsearch.found) {
        return {false, {}, bsearch.comparisons, false, "", 0,
                "No active parked session found for " + plate + "."};
    }

    const VehicleRecord& foundRec = active[bsearch.index];
    SlotNode* slot = slots_.findBySlotId(foundRec.slotId);
    if (slot == nullptr || slot->status != SlotStatus::Occupied) {
        return {false, {}, bsearch.comparisons, false, "", 0,
                "Internal inconsistency: slot not occupied."};
    }

    const std::time_t rawNow = (exitTimeOverride > 0) ? exitTimeOverride : std::time(nullptr);
    const std::time_t exitTs = (rawNow < foundRec.entryTime) ? foundRec.entryTime : rawNow;
    const auto [hours, fee] = calculateParkingFee(foundRec.type, foundRec.entryTime, exitTs);

    SessionRecord receipt{
        foundRec.sessionId,
        foundRec.vehicleNumber,
        foundRec.ownerName,
        foundRec.type,
        slot->slotId,
        foundRec.entryTime,
        exitTs,
        hours,
        fee
    };
    completedSessions_.append(receipt);

    // Free slot
    slot->status = SlotStatus::Free;
    slot->parkedVehicle = VehicleRecord{};

    std::ostringstream feeMsg;
    feeMsg << "Exited " << plate << " | Duration " << static_cast<int>(hours)
           << "h | Fee Rs " << static_cast<int>(fee);
    pushAction("EXIT", plate, slot->slotId, feeMsg.str(), exitTs);

    ExitResult res;
    res.success = true;
    res.receipt = receipt;
    res.searchComparisons = bsearch.comparisons;
    res.message = feeMsg.str();

    // Auto-assign freed slot to front of compatible FIFO Waiting Queue
    WaitingQueue& q = queueFor(slot->allowedType);
    WaitEntry nextWaiting;
    if (q.dequeue(nextWaiting)) {
        const int newSid = nextSessionId_++;
        slot->status = SlotStatus::Occupied;
        slot->parkedVehicle = VehicleRecord{
            newSid,
            nextWaiting.vehicleNumber,
            nextWaiting.ownerName,
            nextWaiting.type,
            exitTs,
            slot->slotId
        };
        res.promotedFromQueue = true;
        res.promotedVehicle = nextWaiting.vehicleNumber;
        res.promotedSessionId = newSid;
        pushAction("SLOT_ASSIGNED", nextWaiting.vehicleNumber, slot->slotId,
                   "Auto-assigned from FIFO Queue (Session #" + std::to_string(newSid) + ")",
                   exitTs);
    }

    return res;
}

bool ParkingSystem::cancelWaitingVehicle(std::string_view rawPlate) {
    const std::string plate = normalizePlate(rawPlate);
    WaitEntry removed;
    if (queue2W_.removeByVehicle(plate, removed) ||
        queue4W_.removeByVehicle(plate, removed)) {
        pushAction("QUEUE_CANCEL", plate, "QUEUE-" + vehicleTypeToString(removed.type),
                   "Removed from waiting queue by request");
        return true;
    }
    return false;
}

UndoResult ParkingSystem::undoLastEntry() {
    ActionRecord topAction;
    if (!history_.peek(topAction)) {
        return {false, "History Stack is empty. Nothing to undo."};
    }

    if (topAction.actionType == "ENTRY") {
        SlotNode* slot = slots_.findBySlotId(topAction.slotId);
        if (slot == nullptr || slot->status != SlotStatus::Occupied ||
            slot->parkedVehicle.vehicleNumber != topAction.vehicleNumber) {
            return {false, "Cannot undo: slot state has changed since this entry."};
        }
        slot->status = SlotStatus::Free;
        slot->parkedVehicle = VehicleRecord{};
        history_.pop(topAction);
        return {true, "Popped Stack top & reverted ENTRY for " + topAction.vehicleNumber +
                          " (Slot " + topAction.slotId + " freed)."};
    }

    if (topAction.actionType == "WAITLISTED") {
        WaitEntry removed;
        const bool ok = queue2W_.removeByVehicle(topAction.vehicleNumber, removed) ||
                        queue4W_.removeByVehicle(topAction.vehicleNumber, removed);
        if (!ok) {
            return {false, "Cannot undo: vehicle is no longer in the waiting queue."};
        }
        history_.pop(topAction);
        return {true, "Popped Stack top & removed " + topAction.vehicleNumber +
                          " from waiting queue."};
    }

    return {false, "Top Stack action (" + topAction.actionType +
                       ") cannot be rolled back. Only latest ENTRY or WAITLISTED can be undone."};
}

bool ParkingSystem::addSlot(std::string_view rawSlotId, VehicleType type, std::string& msgOut) {
    const std::string slotId = normalizePlate(rawSlotId);
    if (slotId.empty() || slotId.size() > 10) {
        msgOut = "Invalid Slot ID (e.g., S-07).";
        return false;
    }
    if (!slots_.addSlot(slotId, type, SlotStatus::Free)) {
        msgOut = "Slot " + slotId + " already exists.";
        return false;
    }
    slots_.sortSlotsById();
    pushAction("ADMIN", "-", slotId,
               "Added " + vehicleTypeToString(type) + " slot " + slotId);
    msgOut = "Added slot " + slotId + " (" + vehicleTypeToString(type) + ") and sorted Linked List.";
    return true;
}

bool ParkingSystem::removeSlot(std::string_view rawSlotId, std::string& msgOut) {
    const std::string slotId = normalizePlate(rawSlotId);
    const SlotNode* existing = slots_.findBySlotId(slotId);
    if (existing == nullptr) {
        msgOut = "Slot " + slotId + " not found.";
        return false;
    }
    if (existing->status == SlotStatus::Occupied) {
        msgOut = "Cannot remove " + slotId + " while a vehicle is parked in it.";
        return false;
    }
    slots_.removeSlot(slotId);
    pushAction("ADMIN", "-", slotId, "Removed slot " + slotId);
    msgOut = "Removed slot " + slotId + " from Linked List.";
    return true;
}

bool ParkingSystem::setSlotMaintenance(std::string_view rawSlotId, bool unavailable, std::string& msgOut) {
    const std::string slotId = normalizePlate(rawSlotId);
    const SlotNode* existing = slots_.findBySlotId(slotId);
    if (existing == nullptr) {
        msgOut = "Slot " + slotId + " not found.";
        return false;
    }
    if (existing->status == SlotStatus::Occupied) {
        msgOut = "Cannot change maintenance status while " + slotId + " is OCCUPIED.";
        return false;
    }
    slots_.setMaintenance(slotId, unavailable);
    const std::string stateLabel = unavailable ? "UNAVAILABLE" : "FREE";
    pushAction("ADMIN", "-", slotId, "Marked slot " + slotId + " as " + stateLabel);
    msgOut = "Slot " + slotId + " marked " + stateLabel + ".";
    return true;
}

VehicleLookupResult ParkingSystem::searchVehicle(std::string_view rawPlate) const {
    VehicleLookupResult result;
    const std::string plate = normalizePlate(rawPlate);

    // 1. Sort active parked records and run Binary Search (O(log n))
    std::vector<VehicleRecord> active = slots_.extractActiveVehicles();
    quickSortActiveVehicles(active, ActiveSortKey::VehicleNumber);
    result.activeSearchStats = binarySearchVehicles(active, plate);
    if (result.activeSearchStats.found) {
        result.foundActive = true;
        result.activeRecord = active[result.activeSearchStats.index];
    }

    // 2. Check FIFO Waiting Queues via Linear Search
    const int pos2 = queue2W_.findPosition(plate);
    if (pos2 != -1) {
        result.foundInQueue = true;
        result.queuePosition = pos2;
        result.queueType = VehicleType::TwoWheeler;
    } else {
        const int pos4 = queue4W_.findPosition(plate);
        if (pos4 != -1) {
            result.foundInQueue = true;
            result.queuePosition = pos4;
            result.queueType = VehicleType::FourWheeler;
        }
    }

    // 3. Linear search completed history for previous visits
    const std::vector<SessionRecord> completed = completedSessions_.toVector();
    result.pastSessions = linearSearchSessionsByPlate(completed, plate, result.pastComparisons);
    return result;
}

const SlotNode* ParkingSystem::searchSlotById(std::string_view rawSlotId) const {
    return slots_.findBySlotId(normalizePlate(rawSlotId));
}

SearchStats ParkingSystem::searchCompletedBySessionId(int sessionId, SessionRecord& outRecord) const {
    std::vector<SessionRecord> sessions = completedSessions_.toVector();
    // Ensure sorted by sessionId via Linked List Merge Sort snapshot or simple copy
    SessionLinkedList temp;
    for (const auto& s : sessions) {
        temp.append(s);
    }
    temp.sortBySessionId(true);
    std::vector<SessionRecord> sorted = temp.toVector();

    SearchStats stats = binarySearchSessionById(sorted, sessionId);
    if (stats.found) {
        outRecord = sorted[stats.index];
    }
    return stats;
}

std::vector<VehicleRecord> ParkingSystem::getSortedActiveVehicles(ActiveSortKey key,
                                                                  SortStats& statsOut) const {
    std::vector<VehicleRecord> active = slots_.extractActiveVehicles();
    statsOut = quickSortActiveVehicles(active, key);
    return active;
}

std::vector<SessionRecord> ParkingSystem::getSortedCompletedSessions(SessionSortKey key,
                                                                     SortStats& statsOut) const {
    std::vector<SessionRecord> sessions = completedSessions_.toVector();
    statsOut = mergeSortSessions(sessions, key);
    return sessions;
}

std::vector<SessionRecord> ParkingSystem::sortCompletedListInPlaceByFee(bool descending) {
    completedSessions_.sortByFee(descending);
    return completedSessions_.toVector();
}

LotSummary ParkingSystem::getSummary() const noexcept {
    LotSummary s;
    s.totalSlots = slots_.size();
    s.freeSlots = slots_.countByStatus(SlotStatus::Free);
    s.occupiedSlots = slots_.countByStatus(SlotStatus::Occupied);
    s.unavailableSlots = slots_.countByStatus(SlotStatus::Unavailable);
    s.free2W = slots_.countFreeByType(VehicleType::TwoWheeler);
    s.free4W = slots_.countFreeByType(VehicleType::FourWheeler);
    s.waiting2W = queue2W_.size();
    s.waiting4W = queue4W_.size();
    s.historyCount = history_.size();
    s.completedCount = completedSessions_.size();
    s.totalRevenue = completedSessions_.totalRevenue();
    return s;
}

bool ParkingSystem::saveToFile(std::string_view path) const {
    std::ofstream out{std::string(path)};
    if (!out) {
        return false;
    }

    out << "META|" << nextSessionId_ << '\n';

    const SlotNode* currSlot = slots_.head();
    while (currSlot != nullptr) {
        out << "SLOT|" << currSlot->slotId << '|'
            << (currSlot->allowedType == VehicleType::TwoWheeler ? "2W" : "4W") << '|'
            << slotStatusToString(currSlot->status) << '|'
            << currSlot->parkedVehicle.sessionId << '|'
            << currSlot->parkedVehicle.vehicleNumber << '|'
            << sanitizeField(currSlot->parkedVehicle.ownerName) << '|'
            << currSlot->parkedVehicle.entryTime << '\n';
        currSlot = currSlot->next;
    }

    for (const auto& w : queue2W_.toVector()) {
        out << "WAIT|" << w.vehicleNumber << '|' << sanitizeField(w.ownerName)
            << "|2W|" << w.requestTime << '\n';
    }
    for (const auto& w : queue4W_.toVector()) {
        out << "WAIT|" << w.vehicleNumber << '|' << sanitizeField(w.ownerName)
            << "|4W|" << w.requestTime << '\n';
    }

    for (const auto& sess : completedSessions_.toVector()) {
        out << "SESSION|" << sess.sessionId << '|' << sess.vehicleNumber << '|'
            << sanitizeField(sess.ownerName) << '|'
            << (sess.type == VehicleType::TwoWheeler ? "2W" : "4W") << '|'
            << sess.slotId << '|' << sess.entryTime << '|' << sess.exitTime << '|'
            << sess.durationHours << '|' << sess.feeAmount << '\n';
    }

    // Save history from oldest to newest so pushing on load preserves stack order
    const std::vector<ActionRecord> actions = history_.toVector();
    for (auto it = actions.rbegin(); it != actions.rend(); ++it) {
        out << "ACTION|" << it->actionType << '|' << it->vehicleNumber << '|'
            << it->slotId << '|' << sanitizeField(it->details) << '|'
            << it->timestamp << '\n';
    }

    return out.good();
}

bool ParkingSystem::loadFromFile(std::string_view path) {
    std::ifstream in{std::string(path)};
    if (!in) {
        return false;
    }

    SlotLinkedList loadedSlots;
    WaitingQueue loadedQ2;
    WaitingQueue loadedQ4;
    HistoryStack loadedHistory;
    SessionLinkedList loadedSessions;
    int loadedNextId = 101;

    std::string line;
    try {
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            const std::vector<std::string> cols = splitPipeLine(line);
            if (cols.empty()) continue;

            if (cols[0] == "META" && cols.size() >= 2) {
                loadedNextId = std::stoi(cols[1]);
            } else if (cols[0] == "SLOT" && cols.size() >= 8) {
                const VehicleType vtype = (cols[2] == "2W") ? VehicleType::TwoWheeler : VehicleType::FourWheeler;
                SlotStatus st = SlotStatus::Free;
                if (cols[3] == "OCCUPIED") st = SlotStatus::Occupied;
                else if (cols[3] == "UNAVAILABLE") st = SlotStatus::Unavailable;

                if (loadedSlots.addSlot(cols[1], vtype, st) && st == SlotStatus::Occupied) {
                    SlotNode* node = loadedSlots.findBySlotId(cols[1]);
                    if (node != nullptr) {
                        node->parkedVehicle = VehicleRecord{
                            std::stoi(cols[4]),
                            cols[5],
                            cols[6],
                            vtype,
                            static_cast<std::time_t>(std::stoll(cols[7])),
                            cols[1]
                        };
                    }
                }
            } else if (cols[0] == "WAIT" && cols.size() >= 5) {
                const VehicleType vtype = (cols[3] == "2W") ? VehicleType::TwoWheeler : VehicleType::FourWheeler;
                WaitEntry w{cols[1], cols[2], vtype, static_cast<std::time_t>(std::stoll(cols[4]))};
                if (vtype == VehicleType::TwoWheeler) loadedQ2.enqueue(w);
                else loadedQ4.enqueue(w);
            } else if (cols[0] == "SESSION" && cols.size() >= 10) {
                const VehicleType vtype = (cols[4] == "2W") ? VehicleType::TwoWheeler : VehicleType::FourWheeler;
                loadedSessions.append(SessionRecord{
                    std::stoi(cols[1]),
                    cols[2],
                    cols[3],
                    vtype,
                    cols[5],
                    static_cast<std::time_t>(std::stoll(cols[6])),
                    static_cast<std::time_t>(std::stoll(cols[7])),
                    std::stod(cols[8]),
                    std::stod(cols[9])
                });
            } else if (cols[0] == "ACTION" && cols.size() >= 6) {
                loadedHistory.push(ActionRecord{
                    cols[1], cols[2], cols[3], cols[4],
                    static_cast<std::time_t>(std::stoll(cols[5]))
                });
            }
        }
    } catch (...) {
        return false;
    }

    if (loadedSlots.size() == 0) {
        return false;
    }

    slots_ = std::move(loadedSlots);
    queue2W_ = std::move(loadedQ2);
    queue4W_ = std::move(loadedQ4);
    history_ = std::move(loadedHistory);
    completedSessions_ = std::move(loadedSessions);
    nextSessionId_ = loadedNextId;
    return true;
}

} // namespace pms
