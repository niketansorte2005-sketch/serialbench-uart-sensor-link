CXX ?= g++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -Wpedantic -Wconversion
SRC := firmware/SerialBenchProtocol/src
CPP := $(SRC)/SerialBench.cpp
HDR := $(SRC)/SerialBench.h
BUILD := build
.PHONY: all test demo clean
all: $(BUILD)/link_lab $(BUILD)/protocol_tests
$(BUILD):
	mkdir -p $@
$(BUILD)/link_lab: host/link_lab.cpp $(CPP) $(HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -I$(SRC) host/link_lab.cpp $(CPP) -o $@
$(BUILD)/protocol_tests: tests/protocol_tests.cpp $(CPP) $(HDR) | $(BUILD)
	$(CXX) $(CXXFLAGS) -I$(SRC) tests/protocol_tests.cpp $(CPP) -o $@
test: all
	./$(BUILD)/protocol_tests
	python3 -m unittest discover -s tests -p 'test_*.py' -v
demo: all
	mkdir -p $(BUILD)/demo
	./$(BUILD)/link_lab $(BUILD)/demo/trace.csv
	python3 tools/report.py $(BUILD)/demo/trace.csv $(BUILD)/demo
clean:
	rm -rf $(BUILD)
