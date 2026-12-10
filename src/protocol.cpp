#include "protocol.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace kv {

namespace {

std::string to_upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}

}  // namespace

std::vector<std::string> tokenize_command(const std::string& line) {
    std::vector<std::string> tokens;
    std::string cur;
    bool in_quotes = false;
    bool has_token = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (in_quotes) {
            if (c == '\\' && i + 1 < line.size()) {
                cur.push_back(line[++i]);
            } else if (c == '"') {
                in_quotes = false;
            } else {
                cur.push_back(c);
            }
        } else {
            if (c == '"') {
                in_quotes = true;
                has_token = true;
            } else if (std::isspace(static_cast<unsigned char>(c))) {
                if (has_token) {
                    tokens.push_back(std::move(cur));
                    cur.clear();
                    has_token = false;
                }
            } else {
                cur.push_back(c);
                has_token = true;
            }
        }
    }
    if (has_token) {
        tokens.push_back(std::move(cur));
    }
    return tokens;
}

CommandResult execute_command(const std::string& line, Store& store, AofLog* aof) {
    auto tokens = tokenize_command(line);
    if (tokens.empty()) {
        return {"", false};
    }

    std::string cmd = to_upper(tokens[0]);

    if (cmd == "PING") {
        if (tokens.size() >= 2) {
            return {tokens[1] + "\n", false};
        }
        return {"PONG\n", false};
    }

    if (cmd == "QUIT" || cmd == "EXIT") {
        return {"BYE\n", true};
    }

    if (cmd == "SET") {
        if (tokens.size() != 3 && tokens.size() != 5) {
            return {"ERR usage: SET <key> <value> [EX <seconds>]\n", false};
        }
        std::optional<int64_t> ttl;
        if (tokens.size() == 5) {
            if (to_upper(tokens[3]) != "EX") {
                return {"ERR syntax: expected EX <seconds>\n", false};
            }
            try {
                ttl = std::stoll(tokens[4]);
            } catch (...) {
                return {"ERR invalid TTL value\n", false};
            }
        }
        store.set(tokens[1], tokens[2], ttl);
        if (aof) {
            aof->append_set(tokens[1], tokens[2], ttl);
        }
        return {"OK\n", false};
    }

    if (cmd == "GET") {
        if (tokens.size() != 2) {
            return {"ERR usage: GET <key>\n", false};
        }
        auto val = store.get(tokens[1]);
        if (!val.has_value()) {
            return {"(nil)\n", false};
        }
        return {*val + "\n", false};
    }

    if (cmd == "DEL") {
        if (tokens.size() != 2) {
            return {"ERR usage: DEL <key>\n", false};
        }
        bool deleted = store.del(tokens[1]);
        if (deleted && aof) {
            aof->append_del(tokens[1]);
        }
        return {deleted ? "1\n" : "0\n", false};
    }

    if (cmd == "EXISTS") {
        if (tokens.size() != 2) {
            return {"ERR usage: EXISTS <key>\n", false};
        }
        return {store.exists(tokens[1]) ? "1\n" : "0\n", false};
    }

    if (cmd == "TTL") {
        if (tokens.size() != 2) {
            return {"ERR usage: TTL <key>\n", false};
        }
        return {std::to_string(store.ttl(tokens[1])) + "\n", false};
    }

    if (cmd == "KEYS") {
        auto all = store.keys();
        if (all.empty()) {
            return {"(empty)\n", false};
        }
        std::ostringstream oss;
        for (const auto& k : all) {
            oss << k << '\n';
        }
        return {oss.str(), false};
    }

    if (cmd == "STATS") {
        auto st = store.stats();
        std::ostringstream oss;
        oss << "keys=" << st.keys
            << " hits=" << st.hits
            << " misses=" << st.misses
            << " sets=" << st.sets
            << " dels=" << st.dels
            << " expired=" << st.expired << '\n';
        return {oss.str(), false};
    }

    if (cmd == "COMPACT" || cmd == "SAVE") {
        if (!aof || aof->path().empty()) {
            return {"ERR persistence is disabled\n", false};
        }
        return {aof->compact(store) ? "OK\n" : "ERR compact failed\n", false};
    }

    return {"ERR unknown command '" + cmd + "'\n", false};
}

}  // namespace kv
