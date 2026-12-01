#ifndef MODELS_HPP
#define MODELS_HPP

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>

namespace pms {

/// Vehicle category supported by the parking lot.
enum class VehicleType {
    TwoWheeler,
    FourWheeler
};

/// Operational state of a parking slot.
enum class SlotStatus {
    Free,
    Occupied,
    Unavailable
};

/// Active parking details for a vehicle currently inside a slot.
struct VehicleRecord {
    int sessionId{0};
    std::string vehicleNumber;
    std::string ownerName;
    VehicleType type{VehicleType::FourWheeler};
    std::time_t entryTime{0};
    std::string slotId;
};

/// Completed parking record generated when a vehicle exits.
struct SessionRecord {
    int sessionId{0};
    std::string vehicleNumber;
    std::string ownerName;
    VehicleType type{VehicleType::FourWheeler};
    std::string slotId;
    std::time_t entryTime{0};
    std::time_t exitTime{0};
    double durationHours{0.0};
    double feeAmount{0.0};
};

/// Entry waiting in the FIFO queue when all compatible slots are occupied.
struct WaitEntry {
    std::string vehicleNumber;
    std::string ownerName;
    VehicleType type{VehicleType::FourWheeler};
    std::time_t requestTime{0};
};

/// Operation log item stored in the LIFO History Stack.
struct ActionRecord {
    std::string actionType;
    std::string vehicleNumber;
    std::string slotId;
    std::string details;
    std::time_t timestamp{0};
};

/// Converts VehicleType enum to display code ("2W" or "4W").
inline std::string vehicleTypeToString(VehicleType type) {
    return (type == VehicleType::TwoWheeler) ? "2W" : "4W";
}

/// Converts SlotStatus enum to display label.
inline std::string slotStatusToString(SlotStatus status) {
    switch (status) {
        case SlotStatus::Free:
            return "FREE";
        case SlotStatus::Occupied:
            return "OCCUPIED";
        case SlotStatus::Unavailable:
            return "UNAVAILABLE";
    }
    return "UNKNOWN";
}

/// Normalizes vehicle plate number: removes spaces and uppercases letters.
inline std::string normalizePlate(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (unsigned char ch : raw) {
        if (!std::isspace(ch)) {
            out.push_back(static_cast<char>(std::toupper(ch)));
        }
    }
    return out;
}

/// Validates basic vehicle plate format (alphanumeric, 4 to 15 chars).
inline bool isValidPlate(std::string_view normalized) {
    if (normalized.size() < 4 || normalized.size() > 15) {
        return false;
    }
    for (unsigned char ch : normalized) {
        if (!std::isalnum(ch) && ch != '-') {
            return false;
        }
    }
    return true;
}

/// Formats a UNIX timestamp into YYYY-MM-DD HH:MM:SS.
inline std::string formatTimestamp(std::time_t ts) {
    if (ts <= 0) {
        return "-";
    }
    std::tm tmBuf{};
    localtime_r(&ts, &tmBuf);
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

/// Calculates parking duration in rounded-up billable hours (min 1 hour) and total fee in INR.
inline std::pair<double, double> calculateParkingFee(VehicleType type,
                                                     std::time_t entryTime,
                                                     std::time_t exitTime) {
    double rawSeconds = static_cast<double>(exitTime - entryTime);
    if (rawSeconds < 0.0) {
        rawSeconds = 0.0;
    }
    double hours = std::ceil(rawSeconds / 3600.0);
    if (hours < 1.0) {
        hours = 1.0;
    }
    // 2W: Rs 20 base (1st hr) + Rs 10/extra hr; 4W: Rs 40 base (1st hr) + Rs 20/extra hr
    const double baseRate = (type == VehicleType::TwoWheeler) ? 20.0 : 40.0;
    const double extraRate = (type == VehicleType::TwoWheeler) ? 10.0 : 20.0;
    const double fee = baseRate + (hours - 1.0) * extraRate;
    return {hours, fee};
}

} // namespace pms

#endif // MODELS_HPP
