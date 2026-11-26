#pragma once
// Exceptions.h - complete, header-only exception framework (UNIT IV).
// FROZEN INTERFACE. All exceptions derive (indirectly) from std::exception.
#include <exception>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>

namespace ReliefOps {

namespace detail {
inline std::string num(double v) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << v;
    return os.str();
}
}  // namespace detail

// Common base: stores the diagnostic text and returns it from what().
class ReliefException : public std::exception {
public:
    explicit ReliefException(std::string message) : message_(std::move(message)) {}
    const char* what() const noexcept override { return message_.c_str(); }
private:
    std::string message_;
};

// --- Vehicle-side exceptions (Rishi's modules throw these) -------------------
class CargoOverweightException : public ReliefException {
public:
    CargoOverweightException(int vehicleId, double loadTonnes, double capacityTonnes)
        : ReliefException("[CargoOverweight] Vehicle " + std::to_string(vehicleId) + ": load " +
                          detail::num(loadTonnes) + " t exceeds capacity " + detail::num(capacityTonnes) + " t"),
          vehicleId_(vehicleId), load_(loadTonnes), capacity_(capacityTonnes) {}
    int vehicleId() const noexcept { return vehicleId_; }
    double load() const noexcept { return load_; }
    double capacity() const noexcept { return capacity_; }
private:
    int vehicleId_; double load_; double capacity_;
};

class FuelDepletionException : public ReliefException {
public:
    FuelDepletionException(int vehicleId, double required, double available)
        : ReliefException("[FuelDepletion] Vehicle " + std::to_string(vehicleId) + ": needs " +
                          detail::num(required) + " fuel units but only " + detail::num(available) + " available"),
          vehicleId_(vehicleId), required_(required), available_(available) {}
    int vehicleId() const noexcept { return vehicleId_; }
    double required() const noexcept { return required_; }
    double available() const noexcept { return available_; }
private:
    int vehicleId_; double required_; double available_;
};

class DamagedCorridorException : public ReliefException {
public:
    DamagedCorridorException(int missionId, int damageLevel, int maxPassable)
        : ReliefException("[DamagedCorridor] Mission " + std::to_string(missionId) + ": corridor damage level " +
                          std::to_string(damageLevel) + " exceeds what this vehicle can pass (" +
                          std::to_string(maxPassable) + ")"),
          missionId_(missionId), damage_(damageLevel), maxPassable_(maxPassable) {}
    int missionId() const noexcept { return missionId_; }
    int damageLevel() const noexcept { return damage_; }
    int maxPassable() const noexcept { return maxPassable_; }
private:
    int missionId_; int damage_; int maxPassable_;
};

// --- Inventory / mission / infrastructure exceptions (Sarthak's modules) ------
class InsufficientStockException : public ReliefException {
public:
    InsufficientStockException(int cargoId, int requested, int available)
        : ReliefException("[InsufficientStock] Cargo " + std::to_string(cargoId) + ": requested " +
                          std::to_string(requested) + " but only " + std::to_string(available) + " in stock"),
          cargoId_(cargoId), requested_(requested), available_(available) {}
    int cargoId() const noexcept { return cargoId_; }
    int requested() const noexcept { return requested_; }
    int available() const noexcept { return available_; }
private:
    int cargoId_; int requested_; int available_;
};

class InvalidOperationException : public ReliefException {
public:
    explicit InvalidOperationException(const std::string& reason)
        : ReliefException("[InvalidOperation] " + reason) {}
};

class FileIOException : public ReliefException {
public:
    FileIOException(const std::string& path, const std::string& reason)
        : ReliefException("[FileIO] " + path + ": " + reason) {}
};

class EmptyQueueException : public ReliefException {
public:
    EmptyQueueException() : ReliefException("[EmptyQueue] No pending element in the dispatch queue") {}
};

}  // namespace ReliefOps
