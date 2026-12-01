#include "Models.hpp"
#include "ParkingSystem.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

constexpr const char* kDataFile = "parking_data.txt";

std::string promptLine(const std::string& label) {
    std::cout << label;
    std::string line;
    if (!std::getline(std::cin, line)) {
        return "";
    }
    return line;
}

int promptInt(const std::string& label, int fallback = -1) {
    const std::string raw = promptLine(label);
    if (raw.empty()) {
        return fallback;
    }
    try {
        std::size_t pos = 0;
        const int val = std::stoi(raw, &pos);
        if (pos != raw.size()) {
            return fallback;
        }
        return val;
    } catch (...) {
        return fallback;
    }
}

pms::VehicleType promptVehicleType() {
    while (true) {
        const std::string raw = promptLine("Vehicle Type (1 = 2-Wheeler, 2 = 4-Wheeler): ");
        if (raw == "1" || raw == "2W" || raw == "2w") {
            return pms::VehicleType::TwoWheeler;
        }
        if (raw == "2" || raw == "4W" || raw == "4w") {
            return pms::VehicleType::FourWheeler;
        }
        std::cout << "  Please enter 1 (2W) or 2 (4W).\n";
    }
}

void printSeparator(char ch = '-', int width = 76) {
    std::cout << std::string(static_cast<std::size_t>(width), ch) << '\n';
}

void printBanner(const pms::ParkingSystem& sys) {
    const pms::LotSummary s = sys.getSummary();
    std::cout << '\n';
    printSeparator('=');
    std::cout << "  RTU PARKING MANAGEMENT SYSTEM  |  DSA: LinkedList, Queue, Stack, Search, Sort\n";
    printSeparator('=');
    std::cout << "  Slots: " << s.totalSlots
              << "  | Free: " << s.freeSlots << " (2W:" << s.free2W << ", 4W:" << s.free4W << ")"
              << "  | Occupied: " << s.occupiedSlots
              << "  | Unavail: " << s.unavailableSlots << '\n';
    std::cout << "  Queue: " << (s.waiting2W + s.waiting4W)
              << " (2W:" << s.waiting2W << ", 4W:" << s.waiting4W << ")"
              << "  | Stack Logs: " << s.historyCount
              << "  | Completed: " << s.completedCount
              << "  | Revenue: Rs " << std::fixed << std::setprecision(0) << s.totalRevenue << '\n';
    printSeparator('-');
}

void viewAllSlots(const pms::ParkingSystem& sys) {
    std::cout << "\n[Linked List] All Parking Slots (" << sys.slots().size() << " nodes)\n";
    printSeparator('-', 82);
    std::cout << std::left
              << std::setw(8) << "Slot"
              << std::setw(6) << "Type"
              << std::setw(13) << "Status"
              << std::setw(10) << "Session"
              << std::setw(15) << "Vehicle No"
              << std::setw(16) << "Owner"
              << "Entry Time\n";
    printSeparator('-', 82);

    const pms::SlotNode* curr = sys.slots().head();
    while (curr != nullptr) {
        std::cout << std::left
                  << std::setw(8) << curr->slotId
                  << std::setw(6) << pms::vehicleTypeToString(curr->allowedType)
                  << std::setw(13) << pms::slotStatusToString(curr->status);
        if (curr->status == pms::SlotStatus::Occupied) {
            std::cout << std::setw(10) << ("#" + std::to_string(curr->parkedVehicle.sessionId))
                      << std::setw(15) << curr->parkedVehicle.vehicleNumber
                      << std::setw(16) << curr->parkedVehicle.ownerName.substr(0, 14)
                      << pms::formatTimestamp(curr->parkedVehicle.entryTime);
        } else {
            std::cout << std::setw(10) << "-"
                      << std::setw(15) << "-"
                      << std::setw(16) << "-"
                      << "-";
        }
        std::cout << '\n';
        curr = curr->next;
    }
    printSeparator('-', 82);
}

void handleVehicleEntry(pms::ParkingSystem& sys) {
    std::cout << "\n--- Vehicle Entry & Slot Allocation ---\n";
    const std::string plate = promptLine("Enter Vehicle Number (e.g., RJ14AB1234): ");
    const std::string owner = promptLine("Enter Driver/Owner Name: ");
    const pms::VehicleType vtype = promptVehicleType();

    // First try parking without forcing queue so user can confirm if lot is full
    pms::EntryResult res = sys.enterVehicle(plate, owner, vtype, false);
    if (res.outcome == pms::EntryResult::Outcome::RejectedNoQueue) {
        std::cout << "  Notice: " << res.message << '\n';
        const std::string ans = promptLine("  Add vehicle to FIFO Waiting Queue? (y/n): ");
        if (!ans.empty() && (ans[0] == 'y' || ans[0] == 'Y')) {
            res = sys.enterVehicle(plate, owner, vtype, true);
        } else {
            std::cout << "  Entry cancelled by driver.\n";
            return;
        }
    }
    std::cout << "  => " << res.message << '\n';
}

void handleVehicleExit(pms::ParkingSystem& sys) {
    std::cout << "\n--- Vehicle Exit & Fee Calculation ---\n";
    const std::string plate = promptLine("Enter Vehicle Number to Exit: ");
    const std::string simRaw = promptLine(
        "Simulated parked hours for demo (press Enter for live clock time): ");

    std::time_t exitOverride = 0;
    if (!simRaw.empty()) {
        try {
            const double hrs = std::stod(simRaw);
            const auto lookup = sys.searchVehicle(plate);
            if (lookup.foundActive && hrs > 0.0) {
                exitOverride = lookup.activeRecord.entryTime +
                               static_cast<std::time_t>(hrs * 3600.0);
            }
        } catch (...) {
            std::cout << "  Invalid hours entered; using live clock time.\n";
        }
    }

    const pms::ExitResult res = sys.exitVehicle(plate, exitOverride);
    if (!res.success) {
        std::cout << "  [Error] " << res.message << '\n';
        return;
    }

    printSeparator('-', 52);
    std::cout << "  PARKING FEE RECEIPT (Session #" << res.receipt.sessionId << ")\n";
    printSeparator('-', 52);
    std::cout << "  Vehicle      : " << res.receipt.vehicleNumber
              << " (" << pms::vehicleTypeToString(res.receipt.type) << ")\n"
              << "  Owner        : " << res.receipt.ownerName << '\n'
              << "  Slot Freed   : " << res.receipt.slotId << '\n'
              << "  Entry Time   : " << pms::formatTimestamp(res.receipt.entryTime) << '\n'
              << "  Exit Time    : " << pms::formatTimestamp(res.receipt.exitTime) << '\n'
              << "  Billed Hours : " << static_cast<int>(res.receipt.durationHours) << " hr(s)\n"
              << "  Total Fee    : Rs " << std::fixed << std::setprecision(0)
              << res.receipt.feeAmount << '\n'
              << "  Lookup DSA   : Binary Search (" << res.searchComparisons << " comparisons)\n";
    printSeparator('-', 52);

    if (res.promotedFromQueue) {
        std::cout << "  [Queue Auto-Assign] Dequeued " << res.promotedVehicle
                  << " -> Assigned slot " << res.receipt.slotId
                  << " (Session #" << res.promotedSessionId << ")\n";
    }
}

void handleWaitingQueues(pms::ParkingSystem& sys) {
    std::cout << "\n[FIFO Queue] Waiting Vehicles\n";
    auto printLane = [](const std::string& label, const pms::WaitingQueue& q) {
        std::cout << "\n  " << label << " (" << q.size() << " waiting):\n";
        if (q.isEmpty()) {
            std::cout << "    (empty)\n";
            return;
        }
        const auto list = q.toVector();
        for (std::size_t i = 0; i < list.size(); ++i) {
            std::cout << "    #" << (i + 1) << "  " << list[i].vehicleNumber
                      << "  | Owner: " << list[i].ownerName
                      << "  | Since: " << pms::formatTimestamp(list[i].requestTime) << '\n';
        }
    };

    printLane("2-Wheeler Lane", sys.queue2W());
    printLane("4-Wheeler Lane", sys.queue4W());

    if (!sys.queue2W().isEmpty() || !sys.queue4W().isEmpty()) {
        const std::string plate = promptLine(
            "\nCancel a waiting vehicle? Enter plate (or press Enter to go back): ");
        if (!plate.empty()) {
            if (sys.cancelWaitingVehicle(plate)) {
                std::cout << "  Removed " << pms::normalizePlate(plate) << " from Waiting Queue.\n";
            } else {
                std::cout << "  Vehicle not found in any Waiting Queue.\n";
            }
        }
    }
}

void handleSearch(const pms::ParkingSystem& sys) {
    std::cout << "\n--- Search Module (Binary Search & Linear Search) ---\n"
              << "  1. Search Vehicle by Plate Number (Binary Search on active + Linear on history)\n"
              << "  2. Search Slot by Slot ID (Linear Search on Linked List)\n"
              << "  3. Search Completed Receipt by Session ID (Binary Search)\n";
    const int choice = promptInt("Select option: ");

    if (choice == 1) {
        const std::string plate = promptLine("Enter Vehicle Number: ");
        const auto res = sys.searchVehicle(plate);
        std::cout << "\n  [Binary Search] Active lot comparisons: "
                  << res.activeSearchStats.comparisons << '\n';
        if (res.foundActive) {
            std::cout << "  ACTIVE PARKED: Slot " << res.activeRecord.slotId
                      << " | Session #" << res.activeRecord.sessionId
                      << " | Type: " << pms::vehicleTypeToString(res.activeRecord.type)
                      << " | Owner: " << res.activeRecord.ownerName
                      << " | Entry: " << pms::formatTimestamp(res.activeRecord.entryTime) << '\n';
        } else if (res.foundInQueue) {
            std::cout << "  WAITING QUEUE (" << pms::vehicleTypeToString(res.queueType)
                      << "): Position #" << res.queuePosition << '\n';
        } else {
            std::cout << "  Not currently parked or waiting.\n";
        }

        std::cout << "  [Linear Search] Past sessions checked (" << res.pastComparisons
                  << " comparisons): " << res.pastSessions.size() << " match(es)\n";
        for (const auto& s : res.pastSessions) {
            std::cout << "    - Session #" << s.sessionId << " | Slot " << s.slotId
                      << " | " << static_cast<int>(s.durationHours) << "h | Rs "
                      << static_cast<int>(s.feeAmount) << " | Exit: "
                      << pms::formatTimestamp(s.exitTime) << '\n';
        }
    } else if (choice == 2) {
        const std::string sid = promptLine("Enter Slot ID (e.g., S-01): ");
        const pms::SlotNode* slot = sys.searchSlotById(sid);
        if (slot == nullptr) {
            std::cout << "  Slot not found.\n";
        } else {
            std::cout << "  Slot " << slot->slotId << " ("
                      << pms::vehicleTypeToString(slot->allowedType) << ") -> "
                      << pms::slotStatusToString(slot->status);
            if (slot->status == pms::SlotStatus::Occupied) {
                std::cout << " | Vehicle: " << slot->parkedVehicle.vehicleNumber
                          << " (#" << slot->parkedVehicle.sessionId << ")";
            }
            std::cout << '\n';
        }
    } else if (choice == 3) {
        const int sessionId = promptInt("Enter Session ID (e.g., 101): ");
        pms::SessionRecord rec;
        const auto stats = sys.searchCompletedBySessionId(sessionId, rec);
        std::cout << "  [Binary Search] Comparisons: " << stats.comparisons << '\n';
        if (!stats.found) {
            std::cout << "  Completed session #" << sessionId << " not found.\n";
        } else {
            std::cout << "  Found Session #" << rec.sessionId << ": " << rec.vehicleNumber
                      << " | Slot " << rec.slotId
                      << " | Fee Rs " << static_cast<int>(rec.feeAmount) << '\n';
        }
    }
}

void handleSortedReports(pms::ParkingSystem& sys) {
    std::cout << "\n--- Sorting Reports (Quick Sort & Merge Sort) ---\n"
              << "  1. Active Vehicles sorted by Plate Number (Quick Sort)\n"
              << "  2. Active Vehicles sorted by Entry Time (Quick Sort)\n"
              << "  3. Active Vehicles sorted by Slot ID (Quick Sort)\n"
              << "  4. Completed Sessions sorted by Fee High->Low (Merge Sort)\n"
              << "  5. Completed Sessions sorted by Vehicle Number (Merge Sort)\n"
              << "  6. In-Place Linked List Merge Sort of Completed Sessions by Fee\n";
    const int choice = promptInt("Select option: ");

    pms::SortStats stats;
    if (choice >= 1 && choice <= 3) {
        pms::ActiveSortKey key = pms::ActiveSortKey::VehicleNumber;
        if (choice == 2) key = pms::ActiveSortKey::EntryTime;
        if (choice == 3) key = pms::ActiveSortKey::SlotId;

        const auto list = sys.getSortedActiveVehicles(key, stats);
        std::cout << "\n  [" << stats.algorithm << "] " << list.size()
                  << " records | Comparisons: " << stats.comparisons
                  << " | Moves: " << stats.moves << '\n';
        printSeparator('-', 72);
        for (const auto& v : list) {
            std::cout << "  " << std::left << std::setw(14) << v.vehicleNumber
                      << std::setw(8) << v.slotId
                      << std::setw(6) << pms::vehicleTypeToString(v.type)
                      << std::setw(8) << ("#" + std::to_string(v.sessionId))
                      << std::setw(15) << v.ownerName.substr(0, 14)
                      << pms::formatTimestamp(v.entryTime) << '\n';
        }
    } else if (choice == 4 || choice == 5 || choice == 6) {
        std::vector<pms::SessionRecord> list;
        if (choice == 6) {
            list = sys.sortCompletedListInPlaceByFee(true);
            std::cout << "\n  [In-Place Linked List Merge Sort] Sorted " << list.size()
                      << " SessionNode* items by Fee (High->Low)\n";
        } else {
            const pms::SessionSortKey key = (choice == 4)
                                                ? pms::SessionSortKey::FeeDescending
                                                : pms::SessionSortKey::VehicleNumber;
            list = sys.getSortedCompletedSessions(key, stats);
            std::cout << "\n  [" << stats.algorithm << "] " << list.size()
                      << " records | Comparisons: " << stats.comparisons
                      << " | Moves: " << stats.moves << '\n';
        }
        printSeparator('-', 76);
        for (const auto& s : list) {
            std::cout << "  #" << std::left << std::setw(6) << s.sessionId
                      << std::setw(14) << s.vehicleNumber
                      << std::setw(7) << s.slotId
                      << std::setw(6) << (std::to_string(static_cast<int>(s.durationHours)) + "h")
                      << std::setw(10) << ("Rs " + std::to_string(static_cast<int>(s.feeAmount)))
                      << pms::formatTimestamp(s.exitTime) << '\n';
        }
    }
}

void handleHistoryStack(pms::ParkingSystem& sys) {
    std::cout << "\n[LIFO Stack] Recent Operation History (Newest on Top)\n";
    const auto items = sys.history().toVector();
    if (items.empty()) {
        std::cout << "  Stack is empty.\n";
        return;
    }

    printSeparator('-', 82);
    const std::size_t limit = (items.size() < 15) ? items.size() : 15;
    for (std::size_t i = 0; i < limit; ++i) {
        const auto& a = items[i];
        std::cout << "  " << (i == 0 ? "[TOP] " : "      ")
                  << std::left << std::setw(13) << a.actionType
                  << std::setw(13) << a.vehicleNumber
                  << std::setw(10) << a.slotId
                  << a.details << '\n';
    }
    printSeparator('-', 82);

    const std::string ans = promptLine("Undo/Pop latest reversible ENTRY? (y/n): ");
    if (!ans.empty() && (ans[0] == 'y' || ans[0] == 'Y')) {
        const auto undo = sys.undoLastEntry();
        std::cout << "  => " << undo.message << '\n';
    }
}

void handleAdminMenu(pms::ParkingSystem& sys) {
    std::cout << "\n--- Admin: Linked List Slot Management ---\n"
              << "  1. Add New Parking Slot\n"
              << "  2. Remove Free/Unavailable Slot\n"
              << "  3. Mark Slot UNAVAILABLE (Maintenance)\n"
              << "  4. Mark Slot FREE (Restore from Maintenance)\n";
    const int choice = promptInt("Select option: ");
    std::string msg;

    if (choice == 1) {
        const std::string sid = promptLine("New Slot ID (e.g., S-07): ");
        const pms::VehicleType t = promptVehicleType();
        sys.addSlot(sid, t, msg);
        std::cout << "  => " << msg << '\n';
    } else if (choice == 2) {
        const std::string sid = promptLine("Slot ID to remove: ");
        sys.removeSlot(sid, msg);
        std::cout << "  => " << msg << '\n';
    } else if (choice == 3 || choice == 4) {
        const std::string sid = promptLine("Slot ID: ");
        sys.setSlotMaintenance(sid, choice == 3, msg);
        std::cout << "  => " << msg << '\n';
    }
}

void handleStorageAndDemo(pms::ParkingSystem& sys) {
    std::cout << "\n--- Demo & Storage Options ---\n"
              << "  1. Load Sample Demo Data (2W/4W parked, Queue item, Completed exit)\n"
              << "  2. Save Current State to " << kDataFile << '\n'
              << "  3. Load State from " << kDataFile << '\n'
              << "  4. Reset Lot to Clean 6-Slot Default\n";
    const int choice = promptInt("Select option: ");
    if (choice == 1) {
        sys.loadDemoScenario();
        std::cout << "  => Demo scenario loaded.\n";
    } else if (choice == 2) {
        std::cout << (sys.saveToFile(kDataFile) ? "  => Saved to " : "  => Failed to save ")
                  << kDataFile << '\n';
    } else if (choice == 3) {
        std::cout << (sys.loadFromFile(kDataFile) ? "  => Loaded from " : "  => Could not load ")
                  << kDataFile << '\n';
    } else if (choice == 4) {
        sys.resetToDefaultLot();
        std::cout << "  => Lot reset to clean 6-slot state.\n";
    }
}

} // namespace

int main() {
    pms::ParkingSystem system;

    while (true) {
        printBanner(system);
        std::cout << "  1. View All Parking Slots      (Linked List)\n"
                  << "  2. Vehicle Entry               (Linked List / Queue / Stack)\n"
                  << "  3. Vehicle Exit & Fee          (Binary Search / Queue / Stack)\n"
                  << "  4. View Waiting Queues         (FIFO Queue)\n"
                  << "  5. Search Vehicle / Slot       (Binary & Linear Search)\n"
                  << "  6. Sorted Reports              (Quick Sort & Merge Sort)\n"
                  << "  7. Recent History & Undo       (LIFO Stack)\n"
                  << "  8. Admin: Manage Slots         (Linked List Insert/Delete)\n"
                  << "  9. Demo Scenario & Save/Load   (Optional Local File)\n"
                  << "  0. Exit\n";
        printSeparator('-');

        if (!std::cin) {
            break;
        }
        const int choice = promptInt("Enter choice: ");
        if (!std::cin && choice == -1) {
            break;
        }

        switch (choice) {
            case 1: viewAllSlots(system); break;
            case 2: handleVehicleEntry(system); break;
            case 3: handleVehicleExit(system); break;
            case 4: handleWaitingQueues(system); break;
            case 5: handleSearch(system); break;
            case 6: handleSortedReports(system); break;
            case 7: handleHistoryStack(system); break;
            case 8: handleAdminMenu(system); break;
            case 9: handleStorageAndDemo(system); break;
            case 0:
                std::cout << "Goodbye!\n";
                return 0;
            default:
                std::cout << "  Invalid option. Please choose 0-9.\n";
        }
    }
    return 0;
}
