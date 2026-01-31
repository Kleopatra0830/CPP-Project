# Limit order book: lib, CLI, tests.
# Run from lob/ : make, make cli, make test, make run

CXX       = g++
CXXFLAGS  = -std=c++17 -Wall -Wextra -Iinclude

BUILD     = build
SRC       = src
INC       = include

LOB_SRCS  = $(SRC)/order_book.cpp $(SRC)/matching_engine.cpp
LOB_OBJS  = $(BUILD)/order_book.o $(BUILD)/matching_engine.o
CLI_MAIN  = cli/main.cpp
TEST_MAIN = tests/test_order_book.cpp

.PHONY: all lib cli test run clean

all: lib cli

$(BUILD):
	mkdir -p $(BUILD)

lib: $(BUILD) $(LOB_OBJS)

$(BUILD)/order_book.o: $(SRC)/order_book.cpp $(INC)/order_book.hpp $(INC)/types.hpp
	$(CXX) $(CXXFLAGS) -c -o $@ $(SRC)/order_book.cpp

$(BUILD)/matching_engine.o: $(SRC)/matching_engine.cpp $(INC)/matching_engine.hpp $(INC)/order_book.hpp $(INC)/types.hpp
	$(CXX) $(CXXFLAGS) -c -o $@ $(SRC)/matching_engine.cpp

cli: lib $(BUILD)/cli_main.o
	$(CXX) $(CXXFLAGS) -o $(BUILD)/lob_cli $(BUILD)/cli_main.o $(LOB_OBJS)

$(BUILD)/cli_main.o: $(CLI_MAIN)
	$(CXX) $(CXXFLAGS) -c -o $@ $(CLI_MAIN)

test: lib $(BUILD)/test_main.o
	$(CXX) $(CXXFLAGS) -o $(BUILD)/lob_test $(BUILD)/test_main.o $(LOB_OBJS)
	./$(BUILD)/lob_test

$(BUILD)/test_main.o: $(TEST_MAIN)
	$(CXX) $(CXXFLAGS) -c -o $@ $(TEST_MAIN)

run: cli
	./$(BUILD)/lob_cli

clean:
	rm -rf $(BUILD)
