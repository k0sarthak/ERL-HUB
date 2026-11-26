// FileManager.cpp - binary persistence with std::fstream (UNIT IV).  [Sarthak]
//  * Full-file saves are ATOMIC: temp file -> flush -> rename over the original (a crash never leaves a half-written file).
//  * Dispatch log is append-only: record first, header count second (the count is the commit point).
//  * seekg()/seekp() provide random access (readDispatchLog, readLastDispatchLogs, updateMissionStatusInPlace).
#include "FileManager.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace ReliefOps {

namespace {
constexpr std::uint32_t FORMAT_VERSION = 1;
constexpr char MAGIC_INVENTORY[4] = {'E', 'I', 'N', 'V'};
constexpr char MAGIC_DEPOTS[4]    = {'E', 'D', 'E', 'P'};
constexpr char MAGIC_VEHICLES[4]  = {'E', 'V', 'E', 'H'};
constexpr char MAGIC_MISSIONS[4]  = {'E', 'M', 'I', 'S'};
constexpr char MAGIC_LOG[4]       = {'E', 'L', 'O', 'G'};

FileHeader makeHeader(const char (&magic)[4], std::uint32_t count) {
    FileHeader h{};
    std::memcpy(h.magic, magic, 4);
    h.version = FORMAT_VERSION;
    h.count = count;
    return h;
}

FileHeader readHeader(std::istream& in, const char (&magic)[4], const std::string& path) {
    FileHeader h{};
    in.seekg(0);
    in.read(reinterpret_cast<char*>(&h), sizeof h);
    if (!in || std::memcmp(h.magic, magic, 4) != 0 || h.version != FORMAT_VERSION)
        throw FileIOException(path, "not a valid ERL-HUB data file (bad header)");
    return h;
}

std::uint64_t streamSize(std::istream& in) {       // seekg to the end to learn the file size
    in.seekg(0, std::ios::end);
    std::streamoff end = in.tellg();
    in.seekg(0);
    return end < 0 ? 0 : static_cast<std::uint64_t>(end);
}

// Reads `n` log records starting at record index `start` (seekg to the first one, then one block read).
std::vector<DispatchLogRecord> readLogRange(const std::string& path, std::size_t start, std::size_t n) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw FileIOException(path, "cannot open dispatch log for reading");
    readHeader(in, MAGIC_LOG, path);
    std::vector<DispatchLogRecord> out(n);
    if (n == 0) return out;
    in.seekg(static_cast<std::streamoff>(sizeof(FileHeader) + start * sizeof(DispatchLogRecord)));
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(n * sizeof(DispatchLogRecord)));
    if (!in) throw FileIOException(path, "dispatch log is truncated");
    return out;
}
}  // namespace

FileManager::FileManager(std::string dataDirectory) : dir_(std::move(dataDirectory)) {}

void FileManager::ensureDataDirectory() const {
    std::error_code ec;
    fs::create_directories(dir_, ec);
    if (ec && !fs::is_directory(dir_)) throw FileIOException(dir_, "cannot create data directory: " + ec.message());
}

std::string FileManager::inventoryPath() const   { return (fs::path(dir_) / "inventory.dat").string(); }
std::string FileManager::depotsPath() const      { return (fs::path(dir_) / "depots.dat").string(); }
std::string FileManager::vehiclesPath() const    { return (fs::path(dir_) / "vehicles.dat").string(); }
std::string FileManager::missionsPath() const    { return (fs::path(dir_) / "missions.dat").string(); }
std::string FileManager::dispatchLogPath() const { return (fs::path(dir_) / "dispatch_logs.dat").string(); }
bool FileManager::fileExists(const std::string& path) const { return fs::exists(path); }

// ---------------------------------------------------------------- atomic full-file save / strict load
template <typename Rec>
void FileManager::saveRecords(const std::string& path, const char (&magic)[4], const std::vector<Rec>& records) const {
    static_assert(std::is_trivially_copyable<Rec>::value, "only trivially copyable records may be written raw");
    ensureDataDirectory();
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) throw FileIOException(tmp, "cannot create temporary file");
        FileHeader header = makeHeader(magic, static_cast<std::uint32_t>(records.size()));
        out.write(reinterpret_cast<const char*>(&header), sizeof header);
        if (!records.empty())
            out.write(reinterpret_cast<const char*>(records.data()), static_cast<std::streamsize>(records.size() * sizeof(Rec)));
        out.flush();
        if (!out) {
            out.close();
            std::error_code ignored;
            fs::remove(tmp, ignored);
            throw FileIOException(tmp, "write failed (disk full or no permission); original file left untouched");
        }
    }   // temp file closed here
    std::error_code ec;
    fs::rename(tmp, path, ec);                       // atomic replace on POSIX; MinGW's libstdc++ also replaces
    if (ec && fs::is_regular_file(path)) {           // fallback for platforms that refuse to overwrite
        std::error_code ec2;
        fs::remove(path, ec2);
        fs::rename(tmp, path, ec);
    }
    if (ec) {
        std::error_code ignored;
        fs::remove(tmp, ignored);
        throw FileIOException(path, "cannot replace data file: " + ec.message());
    }
}

template <typename Rec>
std::vector<Rec> FileManager::loadRecords(const std::string& path, const char (&magic)[4]) const {
    static_assert(std::is_trivially_copyable<Rec>::value, "only trivially copyable records may be read raw");
    if (!fs::exists(path)) return {};                // first run: nothing saved yet
    std::ifstream in(path, std::ios::binary);
    if (!in) throw FileIOException(path, "cannot open for reading");
    FileHeader header = readHeader(in, magic, path);
    std::uint64_t expected = sizeof(FileHeader) + static_cast<std::uint64_t>(header.count) * sizeof(Rec);
    if (streamSize(in) != expected) throw FileIOException(path, "file size does not match its record count (corrupt or truncated)");
    std::vector<Rec> records(header.count);
    in.seekg(static_cast<std::streamoff>(sizeof(FileHeader)));
    if (header.count > 0)
        in.read(reinterpret_cast<char*>(records.data()), static_cast<std::streamsize>(header.count * sizeof(Rec)));
    if (!in) throw FileIOException(path, "read failed");
    return records;
}

void FileManager::saveInventory(const std::vector<CargoRecord>& r) const   { saveRecords(inventoryPath(), MAGIC_INVENTORY, r); }
std::vector<CargoRecord> FileManager::loadInventory() const                { return loadRecords<CargoRecord>(inventoryPath(), MAGIC_INVENTORY); }
void FileManager::saveDepots(const std::vector<DepotRecord>& r) const      { saveRecords(depotsPath(), MAGIC_DEPOTS, r); }
std::vector<DepotRecord> FileManager::loadDepots() const                   { return loadRecords<DepotRecord>(depotsPath(), MAGIC_DEPOTS); }
void FileManager::saveVehicles(const std::vector<VehicleRecord>& r) const  { saveRecords(vehiclesPath(), MAGIC_VEHICLES, r); }
std::vector<VehicleRecord> FileManager::loadVehicles() const               { return loadRecords<VehicleRecord>(vehiclesPath(), MAGIC_VEHICLES); }
void FileManager::saveMissions(const std::vector<MissionRecord>& r) const  { saveRecords(missionsPath(), MAGIC_MISSIONS, r); }
std::vector<MissionRecord> FileManager::loadMissions() const               { return loadRecords<MissionRecord>(missionsPath(), MAGIC_MISSIONS); }

// ---------------------------------------------------------------- dispatch log (append-only, random access)
void FileManager::appendDispatchLog(const DispatchLogRecord& record) const {
    ensureDataDirectory();
    const std::string path = dispatchLogPath();
    if (!fs::exists(path)) {                         // first record: create the file with an empty header
        std::ofstream create(path, std::ios::binary | std::ios::trunc);
        FileHeader empty = makeHeader(MAGIC_LOG, 0);
        create.write(reinterpret_cast<const char*>(&empty), sizeof empty);
        create.flush();
        if (!create) throw FileIOException(path, "cannot create dispatch log");
    }
    std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
    if (!f) throw FileIOException(path, "cannot open dispatch log for update");
    FileHeader header = readHeader(f, MAGIC_LOG, path);
    std::uint64_t end = sizeof(FileHeader) + static_cast<std::uint64_t>(header.count) * sizeof(DispatchLogRecord);
    if (streamSize(f) < end) throw FileIOException(path, "dispatch log is truncated");

    f.seekp(static_cast<std::streamoff>(end));       // 1) write the record after the last committed one
    f.write(reinterpret_cast<const char*>(&record), sizeof record);   //    (also overwrites any orphan bytes from a crash)
    f.flush();
    if (!f) throw FileIOException(path, "failed to write dispatch record");

    header.count += 1;                               // 2) commit: patch the record count at the start of the file
    f.seekp(0);
    f.write(reinterpret_cast<const char*>(&header), sizeof header);
    f.flush();
    if (!f) throw FileIOException(path, "failed to update dispatch log header");
}

std::size_t FileManager::dispatchLogCount() const {
    const std::string path = dispatchLogPath();
    if (!fs::exists(path)) return 0;
    std::ifstream in(path, std::ios::binary);
    if (!in) throw FileIOException(path, "cannot open dispatch log for reading");
    return readHeader(in, MAGIC_LOG, path).count;
}

DispatchLogRecord FileManager::readDispatchLog(std::size_t index) const {      // seekg straight to one record
    if (index >= dispatchLogCount()) throw FileIOException(dispatchLogPath(), "dispatch log index out of range");
    return readLogRange(dispatchLogPath(), index, 1).front();
}

std::vector<DispatchLogRecord> FileManager::readLastDispatchLogs(std::size_t n) const {
    std::size_t count = dispatchLogCount();
    std::size_t take = n < count ? n : count;
    return readLogRange(dispatchLogPath(), count - take, take);
}

std::vector<DispatchLogRecord> FileManager::loadDispatchLog() const { return readLastDispatchLogs(dispatchLogCount()); }

void FileManager::rewriteDispatchLog(const std::vector<DispatchLogRecord>& records) const {
    saveRecords(dispatchLogPath(), MAGIC_LOG, records);
}

// ---------------------------------------------------------------- in-place patch of one mission record
bool FileManager::updateMissionStatusInPlace(int missionId, MissionStatus status) const {
    const std::string path = missionsPath();
    if (!fs::exists(path)) return false;
    std::fstream f(path, std::ios::in | std::ios::out | std::ios::binary);
    if (!f) throw FileIOException(path, "cannot open missions file for update");
    FileHeader header = readHeader(f, MAGIC_MISSIONS, path);
    for (std::uint32_t i = 0; i < header.count; ++i) {
        std::streamoff offset = static_cast<std::streamoff>(sizeof(FileHeader) + static_cast<std::uint64_t>(i) * sizeof(MissionRecord));
        MissionRecord rec{};
        f.seekg(offset);                             // find the record
        f.read(reinterpret_cast<char*>(&rec), sizeof rec);
        if (!f) throw FileIOException(path, "missions file is truncated");
        if (rec.missionId != missionId) continue;
        rec.status = static_cast<std::int32_t>(status);
        f.seekp(offset);                             // overwrite exactly this record, nothing else
        f.write(reinterpret_cast<const char*>(&rec), sizeof rec);
        f.flush();
        if (!f) throw FileIOException(path, "failed to patch mission record");
        return true;
    }
    return false;
}

}  // namespace ReliefOps
