#include "aof.hpp"

#include <chrono>
#include <cstdio>
#include <sstream>

namespace kv {

AofLog::AofLog(std::string path) : path_(std::move(path)) {
    if (!path_.empty()) {
        out_.open(path_, std::ios::app);
    }
}

int64_t AofLog::now_unix() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

std::string AofLog::escape(const std::string& s) {
    std::string res;
    res.reserve(s.size());
    for (char c : s) {
        if (c == '\\') {
            res += "\\\\";
        } else if (c == '\t') {
            res += "\\t";
        } else if (c == '\n') {
            res += "\\n";
        } else if (c == '\r') {
            res += "\\r";
        } else {
            res.push_back(c);
        }
    }
    return res;
}

std::string AofLog::unescape(const std::string& s) {
    std::string res;
    res.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char next = s[++i];
            if (next == 't') {
                res.push_back('\t');
            } else if (next == 'n') {
                res.push_back('\n');
            } else if (next == 'r') {
                res.push_back('\r');
            } else {
                res.push_back(next);
            }
        } else {
            res.push_back(s[i]);
        }
    }
    return res;
}

std::size_t AofLog::load(Store& store) {
    if (path_.empty()) {
        return 0;
    }
    std::ifstream in(path_);
    if (!in.is_open()) {
        return 0;
    }

    std::size_t applied = 0;
    std::string line;
    int64_t now = now_unix();

    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '\t')) {
            parts.push_back(item);
        }
        if (parts.size() >= 4 && parts[0] == "SET") {
            std::string key = unescape(parts[1]);
            std::string val = unescape(parts[2]);
            int64_t exp_at = std::stoll(parts[3]);
            if (exp_at == 0) {
                store.set(key, val, std::nullopt);
                ++applied;
            } else if (exp_at > now) {
                store.set(key, val, exp_at - now);
                ++applied;
            }
        } else if (parts.size() >= 2 && parts[0] == "DEL") {
            store.del(unescape(parts[1]));
            ++applied;
        }
    }
    return applied;
}

bool AofLog::append_set(const std::string& key, const std::string& value, std::optional<int64_t> ttl_sec) {
    if (path_.empty()) {
        return true;
    }
    std::lock_guard<std::mutex> lock(mu_);
    if (!out_.is_open()) {
        out_.open(path_, std::ios::app);
        if (!out_.is_open()) {
            return false;
        }
    }
    int64_t exp_at = ttl_sec.has_value() ? (now_unix() + *ttl_sec) : 0;
    out_ << "SET\t" << escape(key) << '\t' << escape(value) << '\t' << exp_at << '\n';
    out_.flush();
    return out_.good();
}

bool AofLog::append_del(const std::string& key) {
    if (path_.empty()) {
        return true;
    }
    std::lock_guard<std::mutex> lock(mu_);
    if (!out_.is_open()) {
        out_.open(path_, std::ios::app);
        if (!out_.is_open()) {
            return false;
        }
    }
    out_ << "DEL\t" << escape(key) << '\n';
    out_.flush();
    return out_.good();
}

bool AofLog::compact(Store& store) {
    if (path_.empty()) {
        return true;
    }
    std::lock_guard<std::mutex> lock(mu_);
    auto entries = store.snapshot();
    std::string tmp_path = path_ + ".tmp";
    std::ofstream tmp(tmp_path, std::ios::trunc);
    if (!tmp.is_open()) {
        return false;
    }
    int64_t now = now_unix();
    for (const auto& e : entries) {
        int64_t exp_at = e.ttl_sec.has_value() ? (now + *e.ttl_sec) : 0;
        tmp << "SET\t" << escape(e.key) << '\t' << escape(e.value) << '\t' << exp_at << '\n';
    }
    tmp.flush();
    if (!tmp.good()) {
        return false;
    }
    tmp.close();

    if (out_.is_open()) {
        out_.close();
    }
    if (std::rename(tmp_path.c_str(), path_.c_str()) != 0) {
        return false;
    }
    out_.open(path_, std::ios::app);
    return out_.is_open();
}

}  // namespace kv
