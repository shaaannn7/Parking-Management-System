# RTU Parking Management System

<p align="center">
  <strong>A C++20 Parking Gate &amp; Bay Management System built entirely on custom from-scratch Data Structures and Algorithms, paired with a native Qt6 Desktop Console, an interactive CLI, and a 10-slide SRS deck.</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/GUI-Qt6_Widgets-41CD52?style=flat-square&logo=qt&logoColor=white" alt="Qt6 Widgets" />
  <img src="https://img.shields.io/badge/DSA-From_Scratch-F59E0B?style=flat-square" alt="Custom DSA" />
  <img src="https://img.shields.io/badge/Tests-ASan_%2B_UBSan-22C55E?style=flat-square" alt="ASan and UBSan Verified" />
</p>

<p align="center">
  <a href="#dsa-implementation--complexity">DSA Architecture</a> •
  <a href="#features--business-rules">Features</a> •
  <a href="#quick-start">Quick Start</a> •
  <a href="#command-bar--controls">GUI Commands</a> •
  <a href="#srs-presentation">SRS Presentation</a>
</p>

---

![RTU Parking Gate Desktop GUI](docs/screenshots/parking_gate_gui.png)

> [!NOTE]
> Every core data structure and algorithm—**Singly Linked Lists, FIFO Queues, LIFO Stacks, Linear/Binary Search, Quick Sort, and Merge Sort**—is manually implemented using custom pointer nodes and explicit memory-safe RAII wrappers (`-Wall -Wextra -Wpedantic -Werror`), without relying on `std::stack`, `std::queue`, `std::list`, `std::sort`, or `std::find`.

---

## Why This Project Stands Out

- **Zero STL Shortcuts in Core DSA:** Explicit node structs (`SlotNode`, `SessionNode`, `QueueNode`, `StackNode`), manual pointer manipulation, in-place Linked List Merge Sort, median-of-three Quick Sort, and Binary Search with live comparison and move counters.
- **Dual Interfaces on One Core Engine:** Both a native **Qt6 Desktop GUI** (`./parking_gui`) and a **Menu-Driven CLI** (`./parking_app`) link directly to the same `ParkingSystem` business logic layer.
- **Asphalt & Signal Amber Qt6 UI:** Custom `QPainter`-driven components including an animated gate barrier arm with live occupancy ring (`GateBarrierWidget`), hover-lift bay tiles with arrival/exit ripples (`ParkingBayTile`), rolling telemetry counters (`RollingNumberLabel`), and a thermal checkout receipt slip (`ThermalReceiptCard`).
- **Sanitizer-Verified Reliability:** Automated unit, edge-case, persistence, and GUI click smoke tests verified under AddressSanitizer and UndefinedBehaviorSanitizer (`make check`).

---

## System Architecture

```mermaid
flowchart TB
    UI["<b>Presentation Layer</b><br/>Qt6 Desktop GUI (gui_main.cpp) • Menu-Driven C++ CLI (main.cpp)"]
    APP["<b>Application Layer (ParkingSystem)</b><br/>Duplicate Guard • Slot Allocation • Queue Auto-Promotion • Fee Billing • Undo"]
    DSA["<b>Custom DSA Layer</b><br/>SlotLinkedList &amp; SessionLinkedList • WaitingQueue (2W/4W) • HistoryStack • Search &amp; Sort"]
    STORE["<b>Optional Local Persistence</b><br/>Pipe-delimited state serialization (parking_data.txt)"]

    UI --> APP
    APP --> DSA
    APP --> STORE
```

---

## DSA Implementation & Complexity

| DSA Topic | Custom Class / Functions | Implementation | Role in System | Time Complexity |
|---|---|---|---|---|
| **Linked List** | `SlotLinkedList`, `SessionLinkedList` | [LinkedList.hpp](include/LinkedList.hpp), [LinkedList.cpp](src/LinkedList.cpp) | Dynamic slot nodes (`FREE`, `OCCUPIED`, `UNAVAILABLE`), Admin insert/delete, completed receipts | Insert tail: `O(1)`<br/>Lookup / Delete: `O(n)`<br/>In-place Merge Sort: `O(n log n)` |
| **Queue (FIFO)** | `WaitingQueue` | [Queue.hpp](include/Queue.hpp), [Queue.cpp](src/Queue.cpp) | Separate `2W` and `4W` waiting lanes when compatible bays are full; auto-promotes front vehicle on exit | `enqueue`: `O(1)`<br/>`dequeue`: `O(1)`<br/>`findPosition`: `O(n)` |
| **Stack (LIFO)** | `HistoryStack` | [Stack.hpp](include/Stack.hpp), [Stack.cpp](src/Stack.cpp) | Logs gate actions newest-first (`ENTRY`, `WAITLISTED`, `EXIT`, `SLOT_ASSIGNED`, `ADMIN`) & powers `undoLastEntry()` | `push` / `pop` / `peek`: `O(1)` |
| **Searching** | `binarySearchVehicles`, `binarySearchSessionById`, `linearSearchVehicles`, `linearSearchSessionsByPlate` | [SearchSort.hpp](include/SearchSort.hpp), [SearchSort.cpp](src/SearchSort.cpp) | Fast active plate lookup on exit/search, receipt lookup by session ID, linked-slot & past-visit scans | Binary Search: `O(log n)`<br/>Linear Search: `O(n)` |
| **Sorting** | `quickSortActiveVehicles`, `mergeSortSessions`, `SlotLinkedList::sortSlotsById`, `SessionLinkedList::sortByFee` | [SearchSort.cpp](src/SearchSort.cpp), [LinkedList.cpp](src/LinkedList.cpp) | Median-of-3 Quick Sort for active vehicles (Plate, Entry Time, Slot ID); Merge Sort for billing receipts & linked lists | Quick Sort: `O(n log n)` avg<br/>Merge Sort: `O(n log n)` worst |

---

## Features & Business Rules

1. **One Active Session Per Vehicle:** Normalizes plates (strips spaces, uppercases) and rejects duplicates across both currently parked slots and `2W`/`4W` waiting queues.
2. **Compatible Bay Allocation:** Assigns the first matching `FREE` slot (`2W` or `4W`) in `SlotLinkedList`, skipping `UNAVAILABLE` maintenance bays.
3. **Automatic FIFO Queue Promotion:** When all bays of a category are occupied, arrivals can join that category's `WaitingQueue`. As soon as a compatible bay is freed on checkout, the front vehicle is automatically dequeued and assigned a new session.
4. **Hourly Fee Engine (`calculateParkingFee`):**
   - **2-Wheeler (`2W`):** ₹20 for the first hour + ₹10 per additional hour (rounded up, minimum 1 hour).
   - **4-Wheeler (`4W`):** ₹40 for the first hour + ₹20 per additional hour (rounded up, minimum 1 hour).
   - Supports both live system clock duration and simulated demo hours for testing multi-hour billing.
5. **LIFO Undo (`undoLastEntry`):** Pops and reverts the latest `ENTRY` or `WAITLISTED` operation directly from the top of `HistoryStack`, safely refusing to roll back completed exits.
6. **File Persistence:** Saves and reloads slots, queues, stack history, completed sessions, and session ID counter via `parking_data.txt`.

---

## Command Bar & Controls

In the Qt6 GUI, click any bay tile directly or press **`Ctrl+K`** to focus the top command bar:

| Command | Action | DSA Exercised |
|---|---|---|
| `demo` | Load realistic sample scenario (`2W`/`4W` bays, queue, receipt) | All DSA modules |
| `park RJ14AB1234 Rohan 4W` | Park vehicle (or waitlist in `4W` queue if full) | `SlotLinkedList`, `WaitingQueue`, `HistoryStack` |
| `exit RJ14AB1234 3h` | Exit vehicle with 3-hour billing & auto-promote queue | `binarySearchVehicles`, `WaitingQueue::dequeue` |
| `find RJ14AB1234` | Locate vehicle across active bays, queues, and past receipts | `binarySearchVehicles`, `linearSearchSessionsByPlate` |
| `sort fee` / `sort time` / `sort slot` | Open analytics view and run Merge Sort or Quick Sort | `mergeSortSessions`, `quickSortActiveVehicles` |
| `add slot S-07 2W` / `maint S-03` / `remove slot S-07` | Manage dynamic linked-list bay nodes | `SlotLinkedList` + Merge Sort |
| `undo` | Pop and revert latest entry/waitlist action | `HistoryStack::pop` |
| `save` / `load` / `reset` | Persist, restore, or reset lot state | Local file storage |

---

## Quick Start

### Prerequisites

- **Compiler:** `g++` with C++20 support
- **GUI (for `./parking_gui`):** Qt6 Widgets development package + `pkg-config`
  - Ubuntu / Debian: `sudo apt install build-essential qt6-base-dev pkg-config`
  - Arch Linux: `sudo pacman -S base-devel qt6-base pkgconf`
- **SRS Generator (optional):** `python3` with `python-pptx`

### Build & Run

```bash
git clone https://github.com/shaaannn7/Parking-Management-System.git
cd Parking-Management-System

# Build both the CLI (parking_app) and Qt6 Desktop GUI (parking_gui)
make all

# Launch the Qt6 Desktop GUI
make run-gui

# Or launch the menu-driven terminal CLI
make run
```

> [!TIP]
> Click **Load Demo Data** in the GUI sidebar (or choose `9` → `1` in the CLI) on first launch to populate sample `2W`/`4W` bays, an `UNAVAILABLE` maintenance slot, a waiting queue vehicle, and a completed receipt for instant exploration.

### Run Verification Suite

```bash
# Runs C++ unit/integration tests (ASan + UBSan) and offscreen Qt6 GUI click/command smoke tests
make check
```

Individual targets are also available:
- `make cli` — Build only `./parking_app`
- `make gui` — Build only `./parking_gui`
- `make test` — Compile and run `tests/test_parking.cpp` with `-fsanitize=address,undefined`
- `make test-gui` — Run `./parking_gui --smoke-test` under `QT_QPA_PLATFORM=offscreen`
- `make clean` — Remove binaries and generated local state files

---

## SRS Presentation

A matching 10-slide RTU Software Requirements Specification deck is included in the repository:

- **Presentation:** [docs/RTU_Parking_SRS_10_Pages_DSA.pptx](docs/RTU_Parking_SRS_10_Pages_DSA.pptx)
- **Generator Script:** [docs/generate_srs_ppt.py](docs/generate_srs_ppt.py)

Regenerate the slides anytime with:

```bash
python3 docs/generate_srs_ppt.py
```

---

## Project Structure

```text
Parking_Management_System/
├── Makefile
├── README.md
├── include/
│   ├── Models.hpp              # Vehicle/Slot enums, records, plate normalization, fee formula
│   ├── LinkedList.hpp          # SlotLinkedList & SessionLinkedList (with in-place Merge Sort)
│   ├── Queue.hpp               # Custom FIFO WaitingQueue
│   ├── Stack.hpp               # Custom LIFO HistoryStack
│   ├── SearchSort.hpp          # Linear Search, Binary Search, Quick Sort, Merge Sort
│   └── ParkingSystem.hpp       # Application service & local file persistence API
├── src/
│   ├── LinkedList.cpp
│   ├── Queue.cpp
│   ├── Stack.cpp
│   ├── SearchSort.cpp
│   ├── ParkingSystem.cpp
│   ├── main.cpp                # Menu-driven C++20 CLI
│   └── gui_main.cpp            # Qt6 Desktop GUI with custom painted widgets & animations
├── tests/
│   └── test_parking.cpp        # Unit & integration test suite (ASan + UBSan)
└── docs/
    ├── generate_srs_ppt.py
    ├── RTU_Parking_SRS_10_Pages_DSA.pptx
    └── screenshots/
        └── parking_gate_gui.png
```
