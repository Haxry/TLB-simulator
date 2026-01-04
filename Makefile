# ==============================================================================
# Makefile for the Fully-Associative TLB Simulator project
#
#   make            -> build everything (original sim, v2 sim, tests)
#   make test       -> build and run the unit-test suite
#   make run        -> run the v2 simulator with the sample files (LRU, 16 ways)
#   make compare    -> run all policies on the sample trace, 16 ways
#   make clean      -> remove built binaries
# ==============================================================================

CXX      := g++
CXXFLAGS := -O2 -std=c++17 -Wall -Wextra

PT     := PageTableFileNew5
VA     := TLBAccessesFileNew5
WAYS   := 16
ID     := 23119012

.PHONY: all test run compare clean

all: tlb_simulator tlb_simulator_v2 tlb_tests

# Original (unchanged) hand-rolled O(1) LRU simulator.
tlb_simulator: tlb_simulator.cpp
	$(CXX) $(CXXFLAGS) tlb_simulator.cpp -o tlb_simulator

# Enhanced simulator with pluggable policies.
tlb_simulator_v2: tlb_simulator_v2.cpp replacement_policies.hpp
	$(CXX) $(CXXFLAGS) tlb_simulator_v2.cpp -o tlb_simulator_v2

# Unit tests (bundled mini-gtest, no external deps).
tlb_tests: tlb_tests.cpp replacement_policies.hpp mini_gtest.hpp
	$(CXX) $(CXXFLAGS) tlb_tests.cpp -o tlb_tests

test: tlb_tests
	./tlb_tests

run: tlb_simulator_v2
	./tlb_simulator_v2 $(PT) $(VA) LRU $(WAYS) $(ID)

compare: tlb_simulator_v2
	@for p in LRU FIFO RANDOM; do \
		echo "===== $$p ====="; \
		./tlb_simulator_v2 $(PT) $(VA) $$p $(WAYS) $(ID) | grep -E 'HIT RATIO|TOTAL_HITS|EVICTIONS'; \
	done

clean:
	rm -f tlb_simulator tlb_simulator_v2 tlb_tests
