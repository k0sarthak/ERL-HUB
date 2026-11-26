#pragma once
// TransportManifest.h - dynamically allocated cargo manifest (UNIT II dynamic memory).  [Owner: Sarthak]
// Owns a heap array of CargoLine. Follows the Rule of Three (+ swap) so every copy is a DEEP copy.
#include <cstddef>
#include <iosfwd>
#include <vector>
#include "Common.h"
#include "Exceptions.h"
#include "Records.h"

namespace ReliefOps::Logistics {

struct CargoLine { int cargoId = 0; int quantity = 0; double unitWeightKg = 0.0; };

class TransportManifest {
public:
    TransportManifest();                                                   // empty manifest, small default capacity
    TransportManifest(int manifestId, int missionId, std::size_t capacity);   // DYNAMIC constructor: capacity chosen at run time
    TransportManifest(int manifestId, int missionId,
                      const CargoLine* lines, std::size_t count);          // PARAMETERISED constructor (copies the lines)
    TransportManifest(const TransportManifest& other);                     // DEEP copy constructor
    TransportManifest& operator=(const TransportManifest& other);          // deep copy assignment (copy-and-swap)
    ~TransportManifest();                                                  // releases the heap array
    void swap(TransportManifest& other) noexcept;

    // Adds a line; merges quantities if the cargo is already present (no duplicate lines); grows the array when full.
    void addLine(const CargoLine& line);
    bool containsCargo(int cargoId) const;                                 // duplicate-cargo check
    const CargoLine& line(std::size_t index) const;                        // bounds-checked
    std::size_t lineCount() const { return count_; }
    std::size_t capacity() const { return capacity_; }
    int id() const { return manifestId_; }
    int missionId() const { return missionId_; }
    double totalKg() const;
    double totalTonnes() const { return totalKg() / 1000.0; }

    // Manifest identity: same manifest id, mission id and identical cargo lines.
    bool operator==(const TransportManifest& other) const;
    bool operator!=(const TransportManifest& other) const { return !(*this == other); }

    // Stream operators: << prints a formatted table; >> reads a manifest in this plain-text format:
    //   manifestId missionId lineCount  { cargoId quantity unitWeightKg } x lineCount
    friend std::ostream& operator<<(std::ostream& os, const TransportManifest& m);
    friend std::istream& operator>>(std::istream& is, TransportManifest& m);

    // Explicit binary serialisation helpers (max MAX_LINES lines; throws InvalidOperationException if exceeded)
    void fillRecord(DispatchLogRecord& rec) const;
    static TransportManifest fromRecord(const DispatchLogRecord& rec);

    static int activeManifests();   // live objects - must return to 0 at exit (leak check)

private:
    int manifestId_ = 0;
    int missionId_ = 0;
    CargoLine* lines_ = nullptr;     // dynamically allocated array
    std::size_t count_ = 0;
    std::size_t capacity_ = 0;
    static int activeCount_;
};

}  // namespace ReliefOps::Logistics
