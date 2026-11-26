#pragma once
// ReliefCargo.h - one relief supply item (UNIT II data abstraction).  [Owner: Sarthak]
#include <iosfwd>
#include <string>
#include "Common.h"
#include "Exceptions.h"
#include "Records.h"

namespace ReliefOps::Logistics { class IncidentCommander; }   // forward declaration only (no cycle)

namespace ReliefOps::Inventory {

class ReliefCargo {
public:
    ReliefCargo() = default;
    ReliefCargo(int id, std::string name, int quantity, double unitWeightKg,
                CargoCategory category, Priority priority);          // parameterised constructor

    // const-correct accessors
    int id() const { return id_; }
    const std::string& name() const { return name_; }
    int quantity() const { return quantity_; }
    double unitWeightKg() const { return unitWeightKg_; }
    CargoCategory category() const { return category_; }
    Priority priority() const { return priority_; }
    bool isMedical() const { return category_ == CargoCategory::Medicine; }
    double totalWeightKg() const { return quantity_ * unitWeightKg_; }
    bool hasStock(int units) const { return units >= 0 && quantity_ >= units; }   // insufficient-stock check

    // Restock: adds units (units must be > 0).
    ReliefCargo& operator+=(int units);
    // Deduct on departure: throws InsufficientStockException instead of going negative.
    ReliefCargo& operator-=(int units);
    // Duplicate-cargo check: two cargo objects are "the same item" when their IDs match.
    bool operator==(const ReliefCargo& other) const { return id_ == other.id_; }
    bool operator!=(const ReliefCargo& other) const { return !(*this == other); }

    CargoRecord toRecord(int depotId) const;
    static ReliefCargo fromRecord(const CargoRecord& rec);

    friend std::ostream& operator<<(std::ostream& os, const ReliefCargo& cargo);   // one table row
    friend class Logistics::IncidentCommander;                                     // UNIT I: friend class

private:
    int id_ = 0;
    std::string name_;
    int quantity_ = 0;
    double unitWeightKg_ = 0.0;
    CargoCategory category_ = CargoCategory::Ration;
    Priority priority_ = Priority::Medium;
};

}  // namespace ReliefOps::Inventory
