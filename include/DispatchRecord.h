#pragma once
// DispatchRecord.h - one completed dispatch (history entry).  [Owner: Sarthak]
// Contains a TransportManifest BY VALUE, so copying a DispatchRecord triggers the manifest's deep copy.
#include "Records.h"
#include "TransportManifest.h"

namespace ReliefOps::Logistics {

struct DispatchRecord {
    int dispatchId = 0;
    int missionId = 0;
    int vehicleId = 0;
    int depotId = 0;
    double tonnes = 0.0;
    long long timestamp = 0;
    TransportManifest manifest;

    DispatchLogRecord toRecord() const;                                   // explicit serialisation
    static DispatchRecord fromRecord(const DispatchLogRecord& rec);
};

}  // namespace ReliefOps::Logistics
