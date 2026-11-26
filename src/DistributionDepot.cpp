// DistributionDepot.cpp - depot stock, += / -= operators, snapshots and overloaded allocation.  [Sarthak]
#include "DistributionDepot.h"
#include <algorithm>
#include <ostream>
#include <utility>
#include "Manipulators.h"

namespace ReliefOps::Inventory {

DistributionDepot::DistributionDepot(int id, std::string location, Coordinates coords)
    : id_(id), location_(std::move(location)), coords_(coords) {
    if (id_ <= 0) throw InvalidOperationException("Depot ID must be positive");
    if (location_.empty()) throw InvalidOperationException("Depot needs a location name");
}

void DistributionDepot::addCargo(const ReliefCargo& cargo) {
    if (stock_.count(cargo.id()) != 0)
        throw InvalidOperationException("Cargo " + std::to_string(cargo.id()) + " already exists in depot " + std::to_string(id_) + " (use restock)");
    stock_.emplace(cargo.id(), cargo);
}

bool DistributionDepot::hasCargo(int cargoId) const { return stock_.count(cargoId) != 0; }

int DistributionDepot::stockOf(int cargoId) const {
    auto it = stock_.find(cargoId);
    return it == stock_.end() ? 0 : it->second.quantity();
}

bool DistributionDepot::hasStock(int cargoId, int units) const {
    auto it = stock_.find(cargoId);
    return it != stock_.end() && it->second.hasStock(units);
}

const ReliefCargo& DistributionDepot::cargo(int cargoId) const {
    auto it = stock_.find(cargoId);
    if (it == stock_.end()) throw InvalidOperationException("Cargo " + std::to_string(cargoId) + " not found in depot " + std::to_string(id_));
    return it->second;
}

ReliefCargo& DistributionDepot::cargoRef(int cargoId) {          // UNIT I: return by reference
    auto it = stock_.find(cargoId);
    if (it == stock_.end()) throw InvalidOperationException("Cargo " + std::to_string(cargoId) + " not found in depot " + std::to_string(id_));
    return it->second;
}

std::vector<ReliefCargo> DistributionDepot::inventory() const {
    std::vector<ReliefCargo> items;
    items.reserve(stock_.size());
    for (const auto& entry : stock_) items.push_back(entry.second);
    std::sort(items.begin(), items.end(), [](const ReliefCargo& a, const ReliefCargo& b) { return a.id() < b.id(); });
    return items;
}

double DistributionDepot::totalStockTonnes() const {
    double kg = 0.0;
    for (const auto& entry : stock_) kg += entry.second.totalWeightKg();
    return kg / 1000.0;
}

// RESTOCK: merges into an existing item, or registers the item if this depot has not stocked it yet.
DistributionDepot& DistributionDepot::operator+=(const ReliefCargo& incoming) {
    if (incoming.quantity() <= 0) throw InvalidOperationException("Restock quantity must be positive");
    auto it = stock_.find(incoming.id());
    if (it == stock_.end()) stock_.emplace(incoming.id(), incoming);
    else it->second += incoming.quantity();
    return *this;
}

// DEDUCT on departure: never lets stock go negative (ReliefCargo::operator-= throws first).
DistributionDepot& DistributionDepot::operator-=(const ReliefCargo& outgoing) {
    auto it = stock_.find(outgoing.id());
    if (it == stock_.end()) throw InsufficientStockException(outgoing.id(), outgoing.quantity(), 0);
    it->second -= outgoing.quantity();
    return *this;
}

void DistributionDepot::printInventory(std::ostream& os) const {
    os << Fmt::title("DEPOT " + std::to_string(id_) + " - " + location_ + " : INVENTORY")
       << Fmt::col(6) << "ID" << Fmt::col(22) << "Item" << Fmt::col(10) << "Type" << Fmt::col(10) << "Priority"
       << Fmt::rcol(8) << "Qty" << Fmt::rcol(10) << "Unit kg" << Fmt::rcol(12) << "Total kg" << '\n' << Fmt::tableLine;
    std::vector<ReliefCargo> items = inventory();
    std::for_each(items.begin(), items.end(), [&os](const ReliefCargo& c) { os << c << '\n'; });
    os << Fmt::tableLine << "Total stock: " << Fmt::fixed2 << totalStockTonnes() << " t\n";
}

void DistributionDepot::registerVehicle(int vehicleId) {
    if (!hasVehicle(vehicleId)) vehicleIds_.push_back(vehicleId);
}
void DistributionDepot::unregisterVehicle(int vehicleId) {
    vehicleIds_.erase(std::remove(vehicleIds_.begin(), vehicleIds_.end(), vehicleId), vehicleIds_.end());
}
bool DistributionDepot::hasVehicle(int vehicleId) const {
    return std::find(vehicleIds_.begin(), vehicleIds_.end(), vehicleId) != vehicleIds_.end();
}

void DistributionDepot::recordDispatch(const Logistics::DispatchRecord& record) { dispatchRecords_.push_back(record); }

DepotSnapshot DistributionDepot::snapshot() const { return DepotSnapshot{stock_, dispatchRecords_.size()}; }

void DistributionDepot::restore(const DepotSnapshot& snap) {
    stock_ = snap.stock;
    if (dispatchRecords_.size() > snap.dispatchCount)
        dispatchRecords_.erase(dispatchRecords_.begin() + static_cast<std::ptrdiff_t>(snap.dispatchCount), dispatchRecords_.end());
}

DepotRecord DistributionDepot::toRecord() const {
    DepotRecord r{};
    r.depotId = id_;
    copyToField(r.location, NAME_LEN, location_);
    r.x = coords_.x;
    r.y = coords_.y;
    return r;
}

DistributionDepot DistributionDepot::fromRecord(const DepotRecord& rec) {
    return DistributionDepot(rec.depotId, fromField(rec.location, NAME_LEN), Coordinates{rec.x, rec.y});
}

std::vector<CargoRecord> DistributionDepot::toCargoRecords() const {
    std::vector<CargoRecord> out;
    for (const ReliefCargo& c : inventory()) out.push_back(c.toRecord(id_));
    return out;
}

void DistributionDepot::loadCargoRecords(const std::vector<CargoRecord>& records) {
    std::unordered_map<int, ReliefCargo> loaded;
    for (const CargoRecord& r : records)
        if (r.depotId == id_) loaded.emplace(r.cargoId, ReliefCargo::fromRecord(r));
    stock_ = std::move(loaded);          // replace only after every record parsed successfully
}

// ---- UNIT I: overloaded allocation functions (depot passed by non-const reference) --------------------------------

// (1) Volume-based: as many whole units as fit in the payload, limited by stock.
AllocationResult allocateSupplies(DistributionDepot& depot, int cargoId, double payloadTonnes) {
    if (payloadTonnes <= 0.0) throw InvalidOperationException("Payload volume must be positive");
    ReliefCargo& item = depot.cargoRef(cargoId);                       // return-by-reference used here
    int fit = static_cast<int>(payloadTonnes / (item.unitWeightKg() / 1000.0) + 1e-9);   // tolerance: 0.25/0.0025 must give 100, not 99
    if (fit <= 0) throw InvalidOperationException("Payload is too small for one unit of " + item.name());
    if (item.quantity() <= 0) throw InsufficientStockException(cargoId, 1, 0);
    int units = std::min(fit, item.quantity());
    item -= units;
    return AllocationResult{cargoId, units, Logistics::payloadTonnes(units, item.unitWeightKg())};
}

// (2) Priority-based medical triage: exact units of MEDICAL cargo, only for Critical/High urgency.
AllocationResult allocateSupplies(DistributionDepot& depot, int cargoId, int units, Priority urgency) {
    if (urgency != Priority::Critical && urgency != Priority::High)
        throw InvalidOperationException("Medical triage allocation requires Critical or High urgency");
    ReliefCargo& item = depot.cargoRef(cargoId);
    if (!item.isMedical()) throw InvalidOperationException(item.name() + " is not medical cargo");
    item -= units;                                                      // throws InsufficientStockException if short
    return AllocationResult{cargoId, units, Logistics::payloadTonnes(units, item.unitWeightKg())};
}

}  // namespace ReliefOps::Inventory
