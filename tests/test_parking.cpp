#include "LinkedList.hpp"
#include "Models.hpp"
#include "ParkingSystem.hpp"
#include "Queue.hpp"
#include "SearchSort.hpp"
#include "Stack.hpp"

#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

namespace {

void testLinkedListOpsAndSort() {
    pms::SlotLinkedList list;
    assert(list.addSlot("S-03", pms::VehicleType::FourWheeler));
    assert(list.addSlot("S-01", pms::VehicleType::TwoWheeler));
    assert(list.addSlot("S-02", pms::VehicleType::TwoWheeler));
    assert(!list.addSlot("S-01", pms::VehicleType::TwoWheeler)); // duplicate ID rejected

    list.sortSlotsById();
    const pms::SlotNode* n = list.head();
    assert(n != nullptr && n->slotId == "S-01");
    assert(n->next != nullptr && n->next->slotId == "S-02");
    assert(n->next->next != nullptr && n->next->next->slotId == "S-03");
    assert(n->next->next->next == nullptr);

    assert(list.setMaintenance("S-02", true));
    assert(list.findBySlotId("S-02")->status == pms::SlotStatus::Unavailable);
    assert(list.findFirstFreeSlot(pms::VehicleType::TwoWheeler)->slotId == "S-01");
    assert(list.removeSlot("S-02"));
    assert(list.size() == 2);
}

void testStackAndQueuePrimitives() {
    pms::HistoryStack st;
    pms::ActionRecord tmp;
    assert(st.isEmpty());
    assert(!st.pop(tmp));
    assert(!st.peek(tmp));

    st.push({"ENTRY", "RJ14AA1111", "S-01", "first", 100});
    st.push({"EXIT", "RJ14AA1111", "S-01", "second", 200});
    assert(st.size() == 2);
    assert(st.peek(tmp) && tmp.actionType == "EXIT");
    assert(st.pop(tmp) && tmp.actionType == "EXIT");
    assert(st.size() == 1);
    assert(st.pop(tmp) && tmp.actionType == "ENTRY");
    assert(st.isEmpty());

    pms::WaitingQueue q;
    pms::WaitEntry w;
    assert(q.isEmpty());
    assert(!q.dequeue(w));
    q.enqueue({"RJ14AA1111", "A", pms::VehicleType::FourWheeler, 10});
    q.enqueue({"RJ14BB2222", "B", pms::VehicleType::FourWheeler, 20});
    q.enqueue({"RJ14CC3333", "C", pms::VehicleType::FourWheeler, 30});
    assert(q.findPosition("RJ14BB2222") == 2);
    assert(q.removeByVehicle("RJ14BB2222", w) && w.ownerName == "B");
    assert(q.size() == 2);
    assert(q.dequeue(w) && w.vehicleNumber == "RJ14AA1111");
    assert(q.dequeue(w) && w.vehicleNumber == "RJ14CC3333");
    assert(q.isEmpty());
}

void testParkingFlowAndEdgeCases() {
    pms::ParkingSystem sys;
    const std::time_t t0 = 1700000000;

    // 1. Free slot allocation + plate normalization
    auto e1 = sys.enterVehicle(" rj14 ab 1001 ", "Rohan", pms::VehicleType::FourWheeler, true, t0);
    assert(e1.outcome == pms::EntryResult::Outcome::Parked);
    assert(e1.slotId == "S-04");

    // 2. Duplicate active vehicle rejected
    auto dup = sys.enterVehicle("RJ14AB1001", "Rohan", pms::VehicleType::FourWheeler, true, t0 + 10);
    assert(dup.outcome == pms::EntryResult::Outcome::RejectedDuplicate);

    // 3. Invalid plate rejected
    auto inv = sys.enterVehicle("12", "Bad", pms::VehicleType::TwoWheeler, true, t0);
    assert(inv.outcome == pms::EntryResult::Outcome::RejectedInvalid);

    // 4. Fill remaining 4W slots (S-05, S-06)
    auto e2 = sys.enterVehicle("RJ14CD2002", "Neha", pms::VehicleType::FourWheeler, true, t0 + 60);
    auto e3 = sys.enterVehicle("RJ14EF3003", "Vikram", pms::VehicleType::FourWheeler, true, t0 + 120);
    assert(e2.outcome == pms::EntryResult::Outcome::Parked && e2.slotId == "S-05");
    assert(e3.outcome == pms::EntryResult::Outcome::Parked && e3.slotId == "S-06");

    // 5. Full lot -> Reject when enqueueIfFull=false, then Waitlist in FIFO order
    auto noQ = sys.enterVehicle("RJ14GH4004", "Simran", pms::VehicleType::FourWheeler, false, t0 + 180);
    assert(noQ.outcome == pms::EntryResult::Outcome::RejectedNoQueue);

    auto w1 = sys.enterVehicle("RJ14GH4004", "Simran", pms::VehicleType::FourWheeler, true, t0 + 180);
    auto w2 = sys.enterVehicle("RJ14IJ5005", "Aman", pms::VehicleType::FourWheeler, true, t0 + 200);
    assert(w1.outcome == pms::EntryResult::Outcome::Waitlisted && w1.queuePosition == 1);
    assert(w2.outcome == pms::EntryResult::Outcome::Waitlisted && w2.queuePosition == 2);

    // Duplicate while waiting rejected
    auto dupW = sys.enterVehicle("RJ14GH4004", "Simran", pms::VehicleType::FourWheeler, true, t0 + 210);
    assert(dupW.outcome == pms::EntryResult::Outcome::RejectedDuplicate);

    // 6. Undo latest waitlist entry via Stack
    auto undo = sys.undoLastEntry();
    assert(undo.success);
    assert(sys.queue4W().size() == 1);
    assert(!sys.queue4W().containsVehicle("RJ14IJ5005"));

    // 7. Exit parked vehicle after 3 hours -> Fee = Rs 40 + 2*20 = Rs 80, and promote w1
    auto ex = sys.exitVehicle("RJ14AB1001", t0 + 3 * 3600);
    assert(ex.success);
    assert(ex.receipt.durationHours == 3.0);
    assert(ex.receipt.feeAmount == 80.0);
    assert(ex.promotedFromQueue && ex.promotedVehicle == "RJ14GH4004");
    assert(sys.queue4W().isEmpty());

    // Cannot undo completed EXIT/SLOT_ASSIGNED
    auto undoFail = sys.undoLastEntry();
    assert(!undoFail.success);
}

void testSearchAndSortAlgorithms() {
    pms::ParkingSystem sys;
    const std::time_t t0 = 1700000000;

    sys.enterVehicle("RJ14ZZ9999", "Zara", pms::VehicleType::FourWheeler, true, t0 + 300);
    sys.enterVehicle("RJ14AA1111", "Amit", pms::VehicleType::FourWheeler, true, t0 + 100);
    sys.enterVehicle("RJ14MM5555", "Meera", pms::VehicleType::FourWheeler, true, t0 + 200);
    sys.enterVehicle("RJ14BB2222", "Bala", pms::VehicleType::TwoWheeler, true, t0 + 50);

    // Quick Sort by Vehicle Number
    pms::SortStats s1;
    auto byPlate = sys.getSortedActiveVehicles(pms::ActiveSortKey::VehicleNumber, s1);
    assert(byPlate.size() == 4);
    assert(byPlate[0].vehicleNumber == "RJ14AA1111");
    assert(byPlate[1].vehicleNumber == "RJ14BB2222");
    assert(byPlate[2].vehicleNumber == "RJ14MM5555");
    assert(byPlate[3].vehicleNumber == "RJ14ZZ9999");

    // Binary Search & Linear Search
    auto bFound = pms::binarySearchVehicles(byPlate, "RJ14MM5555");
    assert(bFound.found && byPlate[bFound.index].ownerName == "Meera");
    auto bMiss = pms::binarySearchVehicles(byPlate, "RJ14XX0000");
    assert(!bMiss.found);
    auto lFound = pms::linearSearchVehicles(byPlate, "RJ14ZZ9999");
    assert(lFound.found && lFound.index == 3);

    // Exit vehicles with different durations to test Merge Sort on sessions
    sys.exitVehicle("RJ14AA1111", t0 + 100 + 3600);       // 4W 1h = Rs 40
    sys.exitVehicle("RJ14ZZ9999", t0 + 300 + 4 * 3600);   // 4W 4h = Rs 100
    sys.exitVehicle("RJ14BB2222", t0 + 50 + 2 * 3600);    // 2W 2h = Rs 30

    pms::SortStats s2;
    auto sortedSess = sys.getSortedCompletedSessions(pms::SessionSortKey::FeeDescending, s2);
    assert(sortedSess.size() == 3);
    assert(sortedSess[0].feeAmount == 100.0);
    assert(sortedSess[1].feeAmount == 40.0);
    assert(sortedSess[2].feeAmount == 30.0);

    // In-place Linked List Merge Sort
    auto inPlace = sys.sortCompletedListInPlaceByFee(true);
    assert(inPlace.size() == 3 && inPlace[0].vehicleNumber == "RJ14ZZ9999");

    // Binary search by session ID
    pms::SessionRecord foundSess;
    auto sidSearch = sys.searchCompletedBySessionId(sortedSess[1].sessionId, foundSess);
    assert(sidSearch.found && foundSess.vehicleNumber == sortedSess[1].vehicleNumber);
}

void testFilePersistence() {
    const char* fname = "test_parking_state.txt";
    pms::ParkingSystem sys;
    sys.loadDemoScenario();

    const pms::LotSummary before = sys.getSummary();
    assert(sys.saveToFile(fname));

    pms::ParkingSystem restored;
    assert(restored.loadFromFile(fname));
    const pms::LotSummary after = restored.getSummary();

    assert(before.totalSlots == after.totalSlots);
    assert(before.occupiedSlots == after.occupiedSlots);
    assert(before.waiting2W == after.waiting2W);
    assert(before.historyCount == after.historyCount);
    assert(before.completedCount == after.completedCount);
    assert(before.totalRevenue == after.totalRevenue);

    std::remove(fname);
}

} // namespace

int main() {
    testLinkedListOpsAndSort();
    testStackAndQueuePrimitives();
    testParkingFlowAndEdgeCases();
    testSearchAndSortAlgorithms();
    testFilePersistence();

    std::cout << "ALL_PARKING_DSA_TESTS_PASSED\n";
    return 0;
}
