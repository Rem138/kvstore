CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pthread

CORE_SRC = src/store.cpp src/aof.cpp src/protocol.cpp
SERVER_SRC = $(CORE_SRC) src/server.cpp src/main.cpp

.PHONY: all run test clean

all: kvstore

kvstore: $(SERVER_SRC)
	$(CXX) $(CXXFLAGS) -o kvstore $(SERVER_SRC)

run: kvstore
	./kvstore

test: $(CORE_SRC) tests/test_store.cpp
	$(CXX) $(CXXFLAGS) -o test_runner $(CORE_SRC) tests/test_store.cpp
	./test_runner

clean:
	rm -f kvstore test_runner kvstore.aof
