#include <cassert>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <thread>

#include "../src/aof.hpp"
#include "../src/protocol.hpp"
#include "../src/store.hpp"

void test_basic_ops() {
    kv::Store store;
    assert(!store.get("missing").has_value());
    assert(!store.exists("missing"));
    assert(store.ttl("missing") == -2);

    store.set("user:1", "alice");
    assert(store.exists("user:1"));
    assert(store.get("user:1").value() == "alice");
    assert(store.ttl("user:1") == -1);

    assert(store.del("user:1"));
    assert(!store.del("user:1"));
    assert(!store.get("user:1").has_value());
}

void test_ttl_expiration() {
    kv::Store store;
    store.set("temp", "123", 1);
    assert(store.get("temp").value() == "123");
    assert(store.ttl("temp") >= 0);

    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    assert(!store.get("temp").has_value());
    assert(store.ttl("temp") == -2);
}

void test_protocol_and_quotes() {
    kv::Store store;
    auto r1 = kv::execute_command("SET greeting \"hello world\"", store, nullptr);
    assert(r1.response == "OK\n");

    auto r2 = kv::execute_command("GET greeting", store, nullptr);
    assert(r2.response == "hello world\n");

    auto r3 = kv::execute_command("PING", store, nullptr);
    assert(r3.response == "PONG\n");

    auto r4 = kv::execute_command("DEL greeting", store, nullptr);
    assert(r4.response == "1\n");
}

void test_aof_recovery_and_compact() {
    const std::string path = "/tmp/kvstore_test.aof";
    std::remove(path.c_str());

    {
        kv::Store store;
        kv::AofLog aof(path);
        kv::execute_command("SET a 1", store, &aof);
        kv::execute_command("SET b \"two words\"", store, &aof);
        kv::execute_command("DEL a", store, &aof);
        kv::execute_command("SET c persistent EX 60", store, &aof);
        assert(aof.compact(store));
    }

    {
        kv::Store restored;
        kv::AofLog aof(path);
        std::size_t count = aof.load(restored);
        assert(count == 2);
        assert(!restored.get("a").has_value());
        assert(restored.get("b").value() == "two words");
        assert(restored.get("c").value() == "persistent");
        assert(restored.ttl("c") > 0);
    }

    std::remove(path.c_str());
}

int main() {
    test_basic_ops();
    test_ttl_expiration();
    test_protocol_and_quotes();
    test_aof_recovery_and_compact();
    std::cout << "All tests passed.\n";
    return 0;
}
