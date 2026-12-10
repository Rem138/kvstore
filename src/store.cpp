#include "store.hpp"

#include <algorithm>
#include <mutex>

namespace kv {

bool Store::is_expired(const Entry& entry, TimePoint now) {
    return entry.expires_at.has_value() && now >= *entry.expires_at;
}

void Store::set(const std::string& key, const std::string& value, std::optional<int64_t> ttl_sec) {
    std::unique_lock<std::shared_mutex> lock(mu_);
    if (ttl_sec.has_value() && *ttl_sec <= 0) {
        data_.erase(key);
        ++sets_;
        return;
    }

    Entry entry;
    entry.value = value;
    if (ttl_sec.has_value()) {
        entry.expires_at = Clock::now() + std::chrono::seconds(*ttl_sec);
    }
    data_[key] = std::move(entry);
    ++sets_;
}

std::optional<std::string> Store::get(const std::string& key) {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto it = data_.find(key);
    if (it == data_.end()) {
        ++misses_;
        return std::nullopt;
    }
    if (is_expired(it->second, Clock::now())) {
        data_.erase(it);
        ++expired_;
        ++misses_;
        return std::nullopt;
    }
    ++hits_;
    return it->second.value;
}

bool Store::del(const std::string& key) {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto it = data_.find(key);
    if (it == data_.end()) {
        return false;
    }
    bool expired = is_expired(it->second, Clock::now());
    data_.erase(it);
    if (expired) {
        ++expired_;
        return false;
    }
    ++dels_;
    return true;
}

bool Store::exists(const std::string& key) {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto it = data_.find(key);
    if (it == data_.end()) {
        return false;
    }
    if (is_expired(it->second, Clock::now())) {
        data_.erase(it);
        ++expired_;
        return false;
    }
    return true;
}

int64_t Store::ttl(const std::string& key) {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto it = data_.find(key);
    if (it == data_.end()) {
        return -2;
    }
    auto now = Clock::now();
    if (is_expired(it->second, now)) {
        data_.erase(it);
        ++expired_;
        return -2;
    }
    if (!it->second.expires_at.has_value()) {
        return -1;
    }
    auto rem = std::chrono::duration_cast<std::chrono::seconds>(*it->second.expires_at - now).count();
    return rem < 0 ? 0 : rem;
}

std::vector<std::string> Store::keys() {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto now = Clock::now();
    std::vector<std::string> out;
    out.reserve(data_.size());
    for (auto it = data_.begin(); it != data_.end();) {
        if (is_expired(it->second, now)) {
            it = data_.erase(it);
            ++expired_;
        } else {
            out.push_back(it->first);
            ++it;
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::size_t Store::purge_expired() {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto now = Clock::now();
    std::size_t removed = 0;
    for (auto it = data_.begin(); it != data_.end();) {
        if (is_expired(it->second, now)) {
            it = data_.erase(it);
            ++expired_;
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

Stats Store::stats() const {
    std::shared_lock<std::shared_mutex> lock(mu_);
    return Stats{
        data_.size(),
        hits_,
        misses_,
        sets_,
        dels_,
        expired_,
    };
}

std::vector<Store::SnapshotEntry> Store::snapshot() {
    std::unique_lock<std::shared_mutex> lock(mu_);
    auto now = Clock::now();
    std::vector<SnapshotEntry> out;
    out.reserve(data_.size());
    for (auto it = data_.begin(); it != data_.end();) {
        if (is_expired(it->second, now)) {
            it = data_.erase(it);
            ++expired_;
            continue;
        }
        std::optional<int64_t> rem;
        if (it->second.expires_at.has_value()) {
            auto sec = std::chrono::duration_cast<std::chrono::seconds>(
                           *it->second.expires_at - now)
                           .count();
            rem = sec > 0 ? sec : 1;
        }
        out.push_back(SnapshotEntry{it->first, it->second.value, rem});
        ++it;
    }
    return out;
}

}  // namespace kv
