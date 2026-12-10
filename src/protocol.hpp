#pragma once

#include <string>
#include <vector>

#include "aof.hpp"
#include "store.hpp"

namespace kv {

struct CommandResult {
    std::string response;
    bool close_connection = false;
};

std::vector<std::string> tokenize_command(const std::string& line);
CommandResult execute_command(const std::string& line, Store& store, AofLog* aof);

}  // namespace kv
