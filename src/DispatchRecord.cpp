// DispatchRecord.cpp - explicit (de)serialisation of one dispatch history entry.  [Sarthak]
#include "DispatchRecord.h"

namespace ReliefOps::Logistics {

DispatchLogRecord DispatchRecord::toRecord() const {
    DispatchLogRecord r{};
    r.dispatchId = dispatchId;
    r.missionId = missionId;
    r.vehicleId = vehicleId;
    r.depotId = depotId;
    r.timestamp = timestamp;
    r.tonnes = tonnes;
    manifest.fillRecord(r);
    return r;
}

DispatchRecord DispatchRecord::fromRecord(const DispatchLogRecord& rec) {
    DispatchRecord d;
    d.dispatchId = rec.dispatchId;
    d.missionId = rec.missionId;
    d.vehicleId = rec.vehicleId;
    d.depotId = rec.depotId;
    d.timestamp = rec.timestamp;
    d.tonnes = rec.tonnes;
    d.manifest = TransportManifest::fromRecord(rec);
    return d;
}

}  // namespace ReliefOps::Logistics
