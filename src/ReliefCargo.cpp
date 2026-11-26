// ReliefCargo.cpp - UNIT II: data abstraction, const correctness, operator overloading.  [Sarthak]
#include "ReliefCargo.h"
#include <ostream>
#include <utility>
#include "Manipulators.h"

namespace ReliefOps::Inventory {

ReliefCargo::ReliefCargo(int id, std::string name, int quantity, double unitWeightKg,
                         CargoCategory category, Priority priority)
    : id_(id), name_(std::move(name)), quantity_(quantity), unitWeightKg_(unitWeightKg),
      category_(category), priority_(priority) {
    if (id_ <= 0) throw InvalidOperationException("Cargo ID must be positive");
    if (quantity_ < 0) throw InvalidOperationException("Cargo quantity cannot be negative");
    if (unitWeightKg_ <= 0.0) throw InvalidOperationException("Cargo unit weight must be positive");
}

// Restock: += adds units to this item.
ReliefCargo& ReliefCargo::operator+=(int units) {
    if (units <= 0) throw InvalidOperationException("Restock amount must be positive");
    quantity_ += units;
    return *this;
}

// Deduct: -= removes units; the check happens BEFORE modification so stock can never go negative.
ReliefCargo& ReliefCargo::operator-=(int units) {
    if (units <= 0) throw InvalidOperationException("Deduction amount must be positive");
    if (units > quantity_) throw InsufficientStockException(id_, units, quantity_);
    quantity_ -= units;
    return *this;
}

CargoRecord ReliefCargo::toRecord(int depotId) const {
    CargoRecord r{};   // value-init zeroes padding bytes
    r.depotId = depotId;
    r.cargoId = id_;
    r.quantity = quantity_;
    r.category = static_cast<int>(category_);
    r.priority = static_cast<int>(priority_);
    copyToField(r.name, NAME_LEN, name_);
    r.unitWeightKg = unitWeightKg_;
    return r;
}

ReliefCargo ReliefCargo::fromRecord(const CargoRecord& rec) {
    return ReliefCargo(rec.cargoId, fromField(rec.name, NAME_LEN), rec.quantity, rec.unitWeightKg,
                       static_cast<CargoCategory>(rec.category), static_cast<Priority>(rec.priority));
}

std::ostream& operator<<(std::ostream& os, const ReliefCargo& c) {
    os << Fmt::col(6) << c.id_ << Fmt::col(22) << c.name_ << Fmt::col(10) << toString(c.category_)
       << Fmt::col(10) << toString(c.priority_) << Fmt::rcol(8) << c.quantity_
       << Fmt::rcol(10) << Fmt::fixed1 << c.unitWeightKg_ << Fmt::rcol(12) << c.totalWeightKg();
    return os;
}

}  // namespace ReliefOps::Inventory
