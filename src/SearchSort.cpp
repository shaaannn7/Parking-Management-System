#include "SearchSort.hpp"

#include <utility>

namespace pms {

namespace {

bool compareActive(const VehicleRecord& a, const VehicleRecord& b, ActiveSortKey key) {
    switch (key) {
        case ActiveSortKey::VehicleNumber:
            return a.vehicleNumber < b.vehicleNumber;
        case ActiveSortKey::EntryTime:
            if (a.entryTime == b.entryTime) {
                return a.sessionId < b.sessionId;
            }
            return a.entryTime < b.entryTime;
        case ActiveSortKey::SlotId:
            return a.slotId < b.slotId;
    }
    return a.vehicleNumber < b.vehicleNumber;
}

bool compareSession(const SessionRecord& a, const SessionRecord& b, SessionSortKey key) {
    switch (key) {
        case SessionSortKey::FeeDescending:
            if (a.feeAmount == b.feeAmount) {
                return a.sessionId < b.sessionId;
            }
            return a.feeAmount > b.feeAmount;
        case SessionSortKey::FeeAscending:
            if (a.feeAmount == b.feeAmount) {
                return a.sessionId < b.sessionId;
            }
            return a.feeAmount < b.feeAmount;
        case SessionSortKey::VehicleNumber:
            if (a.vehicleNumber == b.vehicleNumber) {
                return a.sessionId < b.sessionId;
            }
            return a.vehicleNumber < b.vehicleNumber;
        case SessionSortKey::DurationDescending:
            if (a.durationHours == b.durationHours) {
                return a.sessionId < b.sessionId;
            }
            return a.durationHours > b.durationHours;
    }
    return a.sessionId < b.sessionId;
}

int partitionActive(std::vector<VehicleRecord>& arr,
                    int low,
                    int high,
                    ActiveSortKey key,
                    SortStats& stats) {
    // Median-of-three pivot selection avoids worst-case on sorted input.
    const int mid = low + (high - low) / 2;
    if (compareActive(arr[mid], arr[low], key)) {
        std::swap(arr[mid], arr[low]);
        ++stats.moves;
    }
    if (compareActive(arr[high], arr[low], key)) {
        std::swap(arr[high], arr[low]);
        ++stats.moves;
    }
    if (compareActive(arr[mid], arr[high], key)) {
        std::swap(arr[mid], arr[high]);
        ++stats.moves;
    }

    const VehicleRecord pivot = arr[high];
    int i = low - 1;
    for (int j = low; j < high; ++j) {
        ++stats.comparisons;
        if (compareActive(arr[j], pivot, key)) {
            ++i;
            if (i != j) {
                std::swap(arr[i], arr[j]);
                ++stats.moves;
            }
        }
    }
    if (i + 1 != high) {
        std::swap(arr[i + 1], arr[high]);
        ++stats.moves;
    }
    return i + 1;
}

void quickSortRec(std::vector<VehicleRecord>& arr,
                  int low,
                  int high,
                  ActiveSortKey key,
                  SortStats& stats) {
    if (low >= high) {
        return;
    }
    const int pivotIdx = partitionActive(arr, low, high, key, stats);
    quickSortRec(arr, low, pivotIdx - 1, key, stats);
    quickSortRec(arr, pivotIdx + 1, high, key, stats);
}

void mergeSessions(std::vector<SessionRecord>& arr,
                   std::vector<SessionRecord>& scratch,
                   std::size_t left,
                   std::size_t mid,
                   std::size_t right,
                   SessionSortKey key,
                   SortStats& stats) {
    std::size_t i = left;
    std::size_t j = mid + 1;
    std::size_t k = left;

    while (i <= mid && j <= right) {
        ++stats.comparisons;
        if (compareSession(arr[i], arr[j], key)) {
            scratch[k++] = arr[i++];
        } else {
            scratch[k++] = arr[j++];
        }
        ++stats.moves;
    }
    while (i <= mid) {
        scratch[k++] = arr[i++];
        ++stats.moves;
    }
    while (j <= right) {
        scratch[k++] = arr[j++];
        ++stats.moves;
    }
    for (std::size_t idx = left; idx <= right; ++idx) {
        arr[idx] = std::move(scratch[idx]);
    }
}

void mergeSortRec(std::vector<SessionRecord>& arr,
                  std::vector<SessionRecord>& scratch,
                  std::size_t left,
                  std::size_t right,
                  SessionSortKey key,
                  SortStats& stats) {
    if (left >= right) {
        return;
    }
    const std::size_t mid = left + (right - left) / 2;
    mergeSortRec(arr, scratch, left, mid, key, stats);
    mergeSortRec(arr, scratch, mid + 1, right, key, stats);
    mergeSessions(arr, scratch, left, mid, right, key, stats);
}

} // namespace

SearchStats linearSearchVehicles(const std::vector<VehicleRecord>& records,
                                 std::string_view normalizedPlate) {
    SearchStats stats{false, 0, 0, "Linear Search O(n)"};
    for (std::size_t i = 0; i < records.size(); ++i) {
        ++stats.comparisons;
        if (records[i].vehicleNumber == normalizedPlate) {
            stats.found = true;
            stats.index = i;
            return stats;
        }
    }
    return stats;
}

SearchStats binarySearchVehicles(const std::vector<VehicleRecord>& sortedByPlate,
                                 std::string_view normalizedPlate) {
    SearchStats stats{false, 0, 0, "Binary Search O(log n)"};
    if (sortedByPlate.empty()) {
        return stats;
    }

    std::size_t low = 0;
    std::size_t high = sortedByPlate.size() - 1;
    while (low <= high) {
        const std::size_t mid = low + (high - low) / 2;
        ++stats.comparisons;
        if (sortedByPlate[mid].vehicleNumber == normalizedPlate) {
            stats.found = true;
            stats.index = mid;
            return stats;
        }
        if (sortedByPlate[mid].vehicleNumber < normalizedPlate) {
            low = mid + 1;
        } else {
            if (mid == 0) {
                break;
            }
            high = mid - 1;
        }
    }
    return stats;
}

std::vector<SessionRecord> linearSearchSessionsByPlate(
    const std::vector<SessionRecord>& sessions,
    std::string_view normalizedPlate,
    std::size_t& comparisonsOut) {
    std::vector<SessionRecord> matches;
    comparisonsOut = 0;
    for (const auto& s : sessions) {
        ++comparisonsOut;
        if (s.vehicleNumber == normalizedPlate) {
            matches.push_back(s);
        }
    }
    return matches;
}

SearchStats binarySearchSessionById(const std::vector<SessionRecord>& sortedById,
                                    int sessionId) {
    SearchStats stats{false, 0, 0, "Binary Search O(log n)"};
    if (sortedById.empty()) {
        return stats;
    }

    std::size_t low = 0;
    std::size_t high = sortedById.size() - 1;
    while (low <= high) {
        const std::size_t mid = low + (high - low) / 2;
        ++stats.comparisons;
        if (sortedById[mid].sessionId == sessionId) {
            stats.found = true;
            stats.index = mid;
            return stats;
        }
        if (sortedById[mid].sessionId < sessionId) {
            low = mid + 1;
        } else {
            if (mid == 0) {
                break;
            }
            high = mid - 1;
        }
    }
    return stats;
}

SortStats quickSortActiveVehicles(std::vector<VehicleRecord>& records,
                                  ActiveSortKey key) {
    SortStats stats{0, 0, "Quick Sort (Median-of-3)"};
    if (records.size() > 1) {
        quickSortRec(records, 0, static_cast<int>(records.size()) - 1, key, stats);
    }
    return stats;
}

SortStats mergeSortSessions(std::vector<SessionRecord>& sessions,
                            SessionSortKey key) {
    SortStats stats{0, 0, "Merge Sort O(n log n)"};
    if (sessions.size() > 1) {
        std::vector<SessionRecord> scratch(sessions.size());
        mergeSortRec(sessions, scratch, 0, sessions.size() - 1, key, stats);
    }
    return stats;
}

} // namespace pms
