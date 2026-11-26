// TransportManifest.cpp - UNIT II: dynamic memory, deep copy, destructor, ==, <<, >>.  [Sarthak]
#include "TransportManifest.h"
#include <algorithm>
#include <istream>
#include <ostream>
#include <utility>
#include "Manipulators.h"

namespace ReliefOps::Logistics {

int TransportManifest::activeCount_ = 0;

TransportManifest::TransportManifest() : lines_(new CargoLine[4]), capacity_(4) { ++activeCount_; }

// DYNAMIC constructor: the capacity is decided at run time and the array is allocated with new[].
TransportManifest::TransportManifest(int manifestId, int missionId, std::size_t capacity)
    : manifestId_(manifestId), missionId_(missionId),
      lines_(new CargoLine[capacity > 0 ? capacity : 1]), capacity_(capacity > 0 ? capacity : 1) {
    ++activeCount_;
}

// PARAMETERISED constructor: copies the supplied lines (merging duplicates).
TransportManifest::TransportManifest(int manifestId, int missionId, const CargoLine* lines, std::size_t count)
    : manifestId_(manifestId), missionId_(missionId),
      lines_(new CargoLine[count > 0 ? count : 1]), capacity_(count > 0 ? count : 1) {
    ++activeCount_;
    try {
        for (std::size_t i = 0; i < count; ++i) addLine(lines[i]);
    } catch (...) {                 // a constructor that throws never runs its destructor: clean up here
        delete[] lines_;
        --activeCount_;
        throw;
    }
}

// DEEP copy constructor: allocates a NEW array and copies the elements (never copies the pointer).
TransportManifest::TransportManifest(const TransportManifest& other)
    : manifestId_(other.manifestId_), missionId_(other.missionId_),
      lines_(new CargoLine[other.capacity_]), count_(other.count_), capacity_(other.capacity_) {
    std::copy(other.lines_, other.lines_ + other.count_, lines_);
    ++activeCount_;
}

// Copy-and-swap assignment: strong exception safety and correct self-assignment.
TransportManifest& TransportManifest::operator=(const TransportManifest& other) {
    TransportManifest copy(other);
    swap(copy);
    return *this;
}

TransportManifest::~TransportManifest() {
    delete[] lines_;
    --activeCount_;
}

void TransportManifest::swap(TransportManifest& other) noexcept {
    std::swap(manifestId_, other.manifestId_);
    std::swap(missionId_, other.missionId_);
    std::swap(lines_, other.lines_);
    std::swap(count_, other.count_);
    std::swap(capacity_, other.capacity_);
}

void TransportManifest::addLine(const CargoLine& line) {
    if (line.cargoId <= 0) throw InvalidOperationException("Manifest line needs a positive cargo ID");
    if (line.quantity <= 0) throw InvalidOperationException("Manifest line quantity must be positive");
    if (line.unitWeightKg <= 0.0) throw InvalidOperationException("Manifest line unit weight must be positive");
    for (std::size_t i = 0; i < count_; ++i) {           // duplicate cargo -> merge quantities
        if (lines_[i].cargoId == line.cargoId) { lines_[i].quantity += line.quantity; return; }
    }
    if (count_ == capacity_) {                           // grow: allocate, copy, then release the old block
        std::size_t newCap = capacity_ * 2;
        CargoLine* bigger = new CargoLine[newCap];
        std::copy(lines_, lines_ + count_, bigger);
        delete[] lines_;
        lines_ = bigger;
        capacity_ = newCap;
    }
    lines_[count_++] = line;
}

bool TransportManifest::containsCargo(int cargoId) const {
    return std::any_of(lines_, lines_ + count_, [cargoId](const CargoLine& l) { return l.cargoId == cargoId; });
}

const CargoLine& TransportManifest::line(std::size_t index) const {
    if (index >= count_) throw InvalidOperationException("Manifest line index out of range");
    return lines_[index];
}

double TransportManifest::totalKg() const {
    double total = 0.0;
    for (std::size_t i = 0; i < count_; ++i) total += lines_[i].quantity * lines_[i].unitWeightKg;
    return total;
}

// Identity: same manifest, same mission and the same cargo lines (order-independent).
bool TransportManifest::operator==(const TransportManifest& other) const {
    if (manifestId_ != other.manifestId_ || missionId_ != other.missionId_ || count_ != other.count_) return false;
    for (std::size_t i = 0; i < count_; ++i) {
        bool found = false;
        for (std::size_t j = 0; j < other.count_ && !found; ++j) {
            found = lines_[i].cargoId == other.lines_[j].cargoId && lines_[i].quantity == other.lines_[j].quantity &&
                    lines_[i].unitWeightKg == other.lines_[j].unitWeightKg;
        }
        if (!found) return false;
    }
    return true;
}

std::ostream& operator<<(std::ostream& os, const TransportManifest& m) {
    os << "Manifest #" << m.manifestId_ << "  (Mission #" << m.missionId_ << ")\n" << Fmt::tableLine
       << Fmt::col(10) << "Cargo ID" << Fmt::rcol(10) << "Quantity" << Fmt::rcol(14) << "Unit kg" << Fmt::rcol(14) << "Line kg" << '\n'
       << Fmt::tableLine;
    for (std::size_t i = 0; i < m.count_; ++i) {
        const CargoLine& l = m.lines_[i];
        os << Fmt::col(10) << l.cargoId << Fmt::rcol(10) << l.quantity << Fmt::rcol(14) << Fmt::fixed1 << l.unitWeightKg
           << Fmt::rcol(14) << Fmt::fixed1 << l.quantity * l.unitWeightKg << '\n';
    }
    os << Fmt::tableLine << "Total: " << Fmt::fixed2 << m.totalTonnes() << " t in " << m.count_ << " line(s)\n";
    return os;
}

// Reads:  manifestId missionId lineCount  { cargoId quantity unitWeightKg } x lineCount
// Parsed into a temporary and swapped in only on success, so bad input never corrupts the target.
std::istream& operator>>(std::istream& is, TransportManifest& m) {
    int manifestId = 0, missionId = 0;
    long lineCount = 0;
    if (!(is >> manifestId >> missionId >> lineCount)) return is;
    if (lineCount < 0 || lineCount > 1000) { is.setstate(std::ios::failbit); return is; }
    TransportManifest temp(manifestId, missionId, static_cast<std::size_t>(lineCount));
    for (long i = 0; i < lineCount; ++i) {
        CargoLine line;
        if (!(is >> line.cargoId >> line.quantity >> line.unitWeightKg)) return is;
        try { temp.addLine(line); } catch (const InvalidOperationException&) { is.setstate(std::ios::failbit); return is; }
    }
    m.swap(temp);
    return is;
}

void TransportManifest::fillRecord(DispatchLogRecord& rec) const {
    if (count_ > MAX_LINES) throw InvalidOperationException("Manifest has more lines than a log record can store");
    rec.manifestId = manifestId_;
    rec.lineCount = static_cast<std::int32_t>(count_);
    for (std::size_t i = 0; i < count_; ++i) {
        rec.lines[i].cargoId = lines_[i].cargoId;
        rec.lines[i].quantity = lines_[i].quantity;
        rec.lines[i].unitWeightKg = lines_[i].unitWeightKg;
    }
}

TransportManifest TransportManifest::fromRecord(const DispatchLogRecord& rec) {
    if (rec.lineCount < 0 || static_cast<std::size_t>(rec.lineCount) > MAX_LINES)
        throw InvalidOperationException("Corrupt manifest record (line count)");
    TransportManifest m(rec.manifestId, rec.missionId, static_cast<std::size_t>(rec.lineCount));
    for (int i = 0; i < rec.lineCount; ++i)
        m.addLine(CargoLine{rec.lines[i].cargoId, rec.lines[i].quantity, rec.lines[i].unitWeightKg});
    return m;
}

int TransportManifest::activeManifests() { return activeCount_; }

}  // namespace ReliefOps::Logistics
