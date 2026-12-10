cmake_minimum_required(VERSION 3.16)
project(kvstore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_library(kvcore
    src/store.cpp
    src/aof.cpp
    src/protocol.cpp
)
target_link_libraries(kvcore PUBLIC Threads::Threads)

add_executable(kvstore
    src/server.cpp
    src/main.cpp
)
target_link_libraries(kvstore PRIVATE kvcore)

enable_testing()
add_executable(test_store tests/test_store.cpp)
target_link_libraries(test_store PRIVATE kvcore)
add_test(NAME store_tests COMMAND test_store)
