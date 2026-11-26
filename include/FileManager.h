#pragma once
// FileManager.h - binary persistence using std::fstream.  [Owner: Sarthak]
// File layout:  FileHeader | record | record | ...   (see Records.h)
//  * Full saves are ATOMIC: write "<file>.tmp", flush, then std::filesystem::rename over the real file.
//  * The dispatch log is APPEND-ONLY: record written first, then the header count is patched with seekp(0).
//  * seekg()/seekp() are used for random access (readDispatchLog, updateMissionStatusInPlace).
#include <cstddef>
#include <string>
#include <vector>
#include "Common.h"
#include "Exceptions.h"
#include "Records.h"

namespace ReliefOps {

class FileManager {
public:
    explicit FileManager(std::string dataDirectory = "data");
    void ensureDataDirectory() const;                         // creates the folder if missing

    // Atomic full-file saves / loads (missing file -> empty vector; corrupt file -> FileIOException)
    void saveInventory(const std::vector<CargoRecord>& records) const;
    std::vector<CargoRecord> loadInventory() const;
    void saveDepots(const std::vector<DepotRecord>& records) const;
    std::vector<DepotRecord> loadDepots() const;
    void saveVehicles(const std::vector<VehicleRecord>& records) const;
    std::vector<VehicleRecord> loadVehicles() const;
    void saveMissions(const std::vector<MissionRecord>& records) const;
    std::vector<MissionRecord> loadMissions() const;

    // Dispatch log (append-only + random access)
    void appendDispatchLog(const DispatchLogRecord& record) const;
    std::size_t dispatchLogCount() const;
    DispatchLogRecord readDispatchLog(std::size_t index) const;              // seekg to one record
    std::vector<DispatchLogRecord> readLastDispatchLogs(std::size_t n) const;
    std::vector<DispatchLogRecord> loadDispatchLog() const;
    void rewriteDispatchLog(const std::vector<DispatchLogRecord>& records) const;   // atomic

    // In-place patch of one mission record (seekg to find it, seekp to overwrite just that record).
    // Returns false when the mission ID is not in the file.
    bool updateMissionStatusInPlace(int missionId, MissionStatus status) const;

    std::string inventoryPath() const;
    std::string depotsPath() const;
    std::string vehiclesPath() const;
    std::string missionsPath() const;
    std::string dispatchLogPath() const;
    bool fileExists(const std::string& path) const;

private:
    template <typename Rec> void saveRecords(const std::string& path, const char (&magic)[4], const std::vector<Rec>& records) const;
    template <typename Rec> std::vector<Rec> loadRecords(const std::string& path, const char (&magic)[4]) const;
    std::string dir_;
};

}  // namespace ReliefOps
