#pragma once

#include <cstdint>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>

#include "store.hpp"

namespace kv {

// Append-only log storing mutations with absolute unix expiration timestamps.
class AofLog {
public:
    explicit AofLog(std::string path);

    std::size_t load(Store& store);
    bool append_set(const std::string& key, const std::string& value, std::optional<int64_t> ttl_sec);
    bool append_del(const std::string& key);
    bool compact(Store& store);

    const std::string& path() const { return path_; }

private:
    static std::string escape(const std::string& s);
    static std::string unescape(const std::string& s);
    static int64_t now_unix();

    std::string path_;
    std::mutex mu_;
    std::ofstream out_;
};

}  // namespace kv
