#pragma once
// Common.h - shared vocabulary for ERL-HUB (enums, coordinates, inline utilities).
// FROZEN INTERFACE. Depends on nothing else in the project.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace ReliefOps {

constexpr std::size_t NAME_LEN = 32;   // width of text fields inside binary records
constexpr std::size_t MAX_LINES = 8;   // max supply / manifest lines stored per persisted record

enum class Priority : int { Critical = 1, High = 2, Medium = 3, Low = 4 };
enum class EmergencyCategory : int { Medical = 1, Rescue = 2, FoodWater = 3, Shelter = 4 };
enum class CargoCategory : int { Ration = 1, Medicine = 2, Water = 3, Blanket = 4 };
enum class MissionStatus : int { Pending = 0, Assigned = 1, InTransit = 2, Completed = 3, Failed = 4 };
enum class VehicleStatus : int { Available = 0, OnMission = 1, Maintenance = 2, OutOfService = 3 };
enum class VehicleType : int { Ground = 1, Aerial = 2, Amphibious = 3, Hybrid = 4 };

struct Coordinates {
    double x = 0.0;   // kilometres on the relief-zone grid
    double y = 0.0;
};

inline const char* toString(Priority p) {
    switch (p) {
        case Priority::Critical: return "Critical";
        case Priority::High:     return "High";
        case Priority::Medium:   return "Medium";
        case Priority::Low:      return "Low";
    }
    return "Unknown";
}
inline const char* toString(EmergencyCategory c) {
    switch (c) {
        case EmergencyCategory::Medical:   return "Medical";
        case EmergencyCategory::Rescue:    return "Rescue";
        case EmergencyCategory::FoodWater: return "Food/Water";
        case EmergencyCategory::Shelter:   return "Shelter";
    }
    return "Unknown";
}
inline const char* toString(CargoCategory c) {
    switch (c) {
        case CargoCategory::Ration:   return "Ration";
        case CargoCategory::Medicine: return "Medicine";
        case CargoCategory::Water:    return "Water";
        case CargoCategory::Blanket:  return "Blanket";
    }
    return "Unknown";
}
inline const char* toString(MissionStatus s) {
    switch (s) {
        case MissionStatus::Pending:   return "Pending";
        case MissionStatus::Assigned:  return "Assigned";
        case MissionStatus::InTransit: return "InTransit";
        case MissionStatus::Completed: return "Completed";
        case MissionStatus::Failed:    return "Failed";
    }
    return "Unknown";
}
inline const char* toString(VehicleStatus s) {
    switch (s) {
        case VehicleStatus::Available:    return "Available";
        case VehicleStatus::OnMission:    return "OnMission";
        case VehicleStatus::Maintenance:  return "Maintenance";
        case VehicleStatus::OutOfService: return "OutOfService";
    }
    return "Unknown";
}
inline const char* toString(VehicleType t) {
    switch (t) {
        case VehicleType::Ground:     return "Ground";
        case VehicleType::Aerial:     return "Aerial";
        case VehicleType::Amphibious: return "Amphibious";
        case VehicleType::Hybrid:     return "Hybrid";
    }
    return "Unknown";
}

// Fixed-width text fields for binary records (never write std::string to disk).
inline void copyToField(char* dest, std::size_t size, const std::string& text) {
    std::memset(dest, 0, size);
    std::memcpy(dest, text.data(), std::min(size - 1, text.size()));
}
inline std::string fromField(const char* src, std::size_t size) {
    std::size_t n = 0;
    while (n < size && src[n] != '\0') ++n;
    return std::string(src, n);
}

namespace Logistics {
// UNIT I - inline utility functions for distance / payload calculations.
inline double distanceKm(const Coordinates& a, const Coordinates& b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}
inline double payloadTonnes(int units, double unitWeightKg) {
    return static_cast<double>(units) * unitWeightKg / 1000.0;
}
inline double fuelRequired(double km, double burnPerKm) { return km * burnPerKm; }
}  // namespace Logistics

}  // namespace ReliefOps
