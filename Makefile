CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
INCLUDES = -Iinclude
SOURCES = main.cpp src/Graph.cpp src/Algorithms.cpp

.PHONY: all test clean

all: SmartRouteFinder

SmartRouteFinder: $(SOURCES) include/Graph.h include/Algorithms.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SOURCES) -o SmartRouteFinder

test: tests/test_algorithms.cpp src/Graph.cpp src/Algorithms.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) tests/test_algorithms.cpp src/Graph.cpp src/Algorithms.cpp -o route_finder_tests
	./route_finder_tests

clean:
	rm -f SmartRouteFinder route_finder_tests
