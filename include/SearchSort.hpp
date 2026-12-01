#ifndef SEARCH_SORT_HPP
#define SEARCH_SORT_HPP

#include "Models.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace pms {

/// Sort criteria for currently parked vehicles.
enum class ActiveSortKey {
    VehicleNumber,
    EntryTime,
    SlotId
};

/// Sort criteria for completed billing sessions.
enum class SessionSortKey {
    FeeDescending,
    FeeAscending,
    VehicleNumber,
    DurationDescending
};

/// Metrics returned by search algorithms for complexity demonstration.
struct SearchStats {
    bool found{false};
    std::size_t index{0};
    std::size_t comparisons{0};
    std::string algorithm;
};

/// Metrics returned by sorting algorithms for complexity demonstration.
struct SortStats {
    std::size_t comparisons{0};
    std::size_t moves{0};
    std::string algorithm;
};

/// Linear Search (O(n)) for an active vehicle by normalized plate number.
SearchStats linearSearchVehicles(const std::vector<VehicleRecord>& records,
                                 std::string_view normalizedPlate);

/// Binary Search (O(log n)) for an active vehicle on a plate-sorted vector.
SearchStats binarySearchVehicles(const std::vector<VehicleRecord>& sortedByPlate,
                                 std::string_view normalizedPlate);

/// Linear Search collecting all completed sessions matching a vehicle plate.
std::vector<SessionRecord> linearSearchSessionsByPlate(
    const std::vector<SessionRecord>& sessions,
    std::string_view normalizedPlate,
    std::size_t& comparisonsOut);

/// Binary Search (O(log n)) for a completed session on a sessionId-sorted vector.
SearchStats binarySearchSessionById(const std::vector<SessionRecord>& sortedById,
                                    int sessionId);

/// Quick Sort (average O(n log n)) for active vehicle records.
SortStats quickSortActiveVehicles(std::vector<VehicleRecord>& records,
                                  ActiveSortKey key);

/// Merge Sort (guaranteed O(n log n)) for completed billing sessions.
SortStats mergeSortSessions(std::vector<SessionRecord>& sessions,
                            SessionSortKey key);

} // namespace pms

#endif // SEARCH_SORT_HPP
