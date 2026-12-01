# RTU Parking Management System (C++ DSA Project)

A complete **Parking Management System** built in **C++20** using custom, from-scratch Data Structures and Algorithms (**Linked List, Queue, Stack, Searching, and Sorting**), accompanied by a matching **10-slide RTU SRS presentation**.

## DSA Mapping

| Requirement | Data Structure / Algorithm | Implementation | Role in Parking System |
|---|---|---|---|
| **Linked List** | Singly Linked List (`SlotLinkedList`, `SessionLinkedList`) | [LinkedList.hpp](include/LinkedList.hpp), [LinkedList.cpp](src/LinkedList.cpp) | Dynamic parking slot management (`FREE`, `OCCUPIED`, `UNAVAILABLE`), Admin add/remove slots, completed session storage |
| **Queue** | FIFO Linked Queue (`WaitingQueue`) | [Queue.hpp](include/Queue.hpp), [Queue.cpp](src/Queue.cpp) | Separate `2W` and `4W` waiting lanes when compatible slots are full; `O(1)` enqueue/dequeue auto-promotion on exit |
| **Stack** | LIFO Linked Stack (`HistoryStack`) | [Stack.hpp](include/Stack.hpp), [Stack.cpp](src/Stack.cpp) | Stores recent parking operations (`ENTRY`, `WAITLISTED`, `EXIT`, `SLOT_ASSIGNED`, `ADMIN`) newest-first & supports `Undo Last Entry` |
| **Searching** | Linear Search (`O(n)`) & Binary Search (`O(log n)`) | [SearchSort.hpp](include/SearchSort.hpp), [SearchSort.cpp](src/SearchSort.cpp) | Linear search across linked slots/queues/past visits; Binary search by normalized vehicle plate & session ID |
| **Sorting** | Quick Sort & Merge Sort (`O(n log n)`) | [SearchSort.cpp](src/SearchSort.cpp), [LinkedList.cpp](src/LinkedList.cpp) | Quick Sort on active parked vehicles (by Plate, Entry Time, Slot ID); Merge Sort on billing reports & in-place on Linked Lists |

## Key Features & Rules

- **One active session per vehicle:** Rejects duplicate entries if a vehicle is already parked or waiting in a queue.
- **One vehicle per occupied slot:** Allocates only compatible `FREE` slots (`2W` or `4W`), skipping `UNAVAILABLE` (maintenance) slots.
- **Automated FIFO Queue Promotion:** When a vehicle exits and frees a slot, the first waiting vehicle in the matching `2W`/`4W` FIFO queue is automatically assigned the slot.
- **Fee Calculation:**
  - **2-Wheeler (`2W`):** ₹20 for the first hour + ₹10 for each additional hour (minimum 1 hour).
  - **4-Wheeler (`4W`):** ₹40 for the first hour + ₹20 for each additional hour (minimum 1 hour).
- **Undo Last Entry (Stack):** Reverts the most recent `ENTRY` or `WAITLISTED` operation by popping from the top of the `HistoryStack`.
- **Optional Local File Persistence:** Save and reload the full lot state (`parking_data.txt`), plus a built-in Demo Scenario loader.

## Desktop GUI & CLI Interfaces

- **Qt6 Desktop GUI (`./parking_gui`)**: Asphalt & Signal Amber control console with animated gate barrier & occupancy ring, interactive bay floor map (`2W`/`4W` zones), thermal gate checkout slip, rolling telemetry counters, waiting queue lane views, LIFO activity log with `TOP` highlight, search/sort analytics, and a quick command bar (`Ctrl+K`: `demo`, `park <plate> [owner] [2W|4W]`, `exit <plate> [Nh]`, `find <plate>`, `sort fee`, `undo`).
- **Interactive CLI (`./parking_app`)**: Menu-driven terminal interface covering all Driver, Attendant, and Admin operations.

## Build & Run

```bash
# Build both CLI and Qt6 GUI applications
make all

# Run the Qt6 Desktop GUI application
make run-gui

# Run the interactive CLI application
make run

# Run C++ unit/integration tests (ASan + UBSan) and GUI smoke tests
make check
```

## Project Structure

```text
Parking_Management_System/
├── Makefile
├── README.md
├── include/
│   ├── Models.hpp
│   ├── LinkedList.hpp
│   ├── Queue.hpp
│   ├── Stack.hpp
│   ├── SearchSort.hpp
│   └── ParkingSystem.hpp
├── src/
│   ├── LinkedList.cpp
│   ├── Queue.cpp
│   ├── Stack.cpp
│   ├── SearchSort.cpp
│   ├── ParkingSystem.cpp
│   ├── main.cpp
│   └── gui_main.cpp
├── tests/
│   └── test_parking.cpp
└── docs/
    ├── generate_srs_ppt.py
    └── RTU_Parking_SRS_10_Pages_DSA.pptx
```
