#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace kv {

struct Stats {
    std::size_t keys = 0;
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t sets = 0;
    std::uint64_t dels = 0;
    std::uint64_t expired = 0;
};

class Store {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    void set(const std::string& key, const std::string& value, std::optional<int64_t> ttl_sec = std::nullopt);
    std::optional<std::string> get(const std::string& key);
    bool del(const std::string& key);
    bool exists(const std::string& key);

    // Returns -2 if key does not exist, -1 if no expiration, or remaining seconds >= 0.
    int64_t ttl(const std::string& key);

    std::vector<std::string> keys();
    std::size_t purge_expired();
    Stats stats() const;

    // Snapshot of all live entries for compaction/save.
    struct SnapshotEntry {
        std::string key;
        std::string value;
        std::optional<int64_t> ttl_sec;
    };
    std::vector<SnapshotEntry> snapshot();

private:
    struct Entry {
        std::string value;
        std::optional<TimePoint> expires_at;
    };

    static bool is_expired(const Entry& entry, TimePoint now);

    mutable std::shared_mutex mu_;
    std::unordered_map<std::string, Entry> data_;
    std::uint64_t hits_ = 0;
    std::uint64_t misses_ = 0;
    std::uint64_t sets_ = 0;
    std::uint64_t dels_ = 0;
    std::uint64_t expired_ = 0;
};

}  // namespace kv
