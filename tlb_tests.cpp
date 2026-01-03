/**
 * ==============================================================================================
 * File: tlb_tests.cpp
 * Purpose:
 *   Unit-test suite for the pluggable replacement policies and the generic AssociativeTLB.
 *   Written in GoogleTest syntax; backed by the bundled mini_gtest.hpp (no dependencies).
 *
 * Build & run:
 *   g++ -O2 -std=c++17 -Wall -Wextra tlb_tests.cpp -o tlb_tests && ./tlb_tests
 *   (or: make test)
 *
 * Coverage:
 *   - LRU    : exact eviction order, MRU promotion saves an entry, update-in-place.
 *   - FIFO   : evicts oldest regardless of access pattern.
 *   - Random : invariants (capacity respected, victim is a resident entry).
 *   - TLB    : hit/miss semantics, eviction counting, capacity-1 edge case.
 *   - Cross-check: generic LRU TLB reproduces the original project's hit/miss counts.
 * ==============================================================================================
 */
#include "mini_gtest.hpp"
#include "replacement_policies.hpp"

#include <vector>
#include <string>
#include <cstdint>

// Convention used throughout: a VPN v maps to PPN (v * 10), so values are easy to verify.
static uint64_t ppnOf(uint64_t vpn) { return vpn * 10; }

// Helper: build a TLB with a named policy.
static AssociativeTLB makeTLB(size_t ways, const std::string& policy, uint64_t seed = 123) {
    return AssociativeTLB(ways, makePolicy(policy, seed));
}

// ============================================================================
// LRU POLICY
// ============================================================================
TEST(LRU, EvictsLeastRecentlyUsed) {
    AssociativeTLB tlb = makeTLB(2, "LRU");
    uint64_t ppn;
    tlb.insert(1, ppnOf(1));           // [1]
    tlb.insert(2, ppnOf(2));           // [2,1]
    tlb.insert(3, ppnOf(3));           // full -> evict LRU=1 -> [3,2]
    EXPECT_FALSE(tlb.lookup(1, ppn));  // 1 evicted
    EXPECT_TRUE(tlb.lookup(2, ppn));
    EXPECT_TRUE(tlb.lookup(3, ppn));
    EXPECT_EQ(tlb.getEvictionCount(), static_cast<size_t>(1));
}

TEST(LRU, AccessPromotesAndSavesEntry) {
    AssociativeTLB tlb = makeTLB(2, "LRU");
    uint64_t ppn;
    tlb.insert(1, ppnOf(1));           // [1]
    tlb.insert(2, ppnOf(2));           // [2,1]
    EXPECT_TRUE(tlb.lookup(1, ppn));   // touch 1 -> [1,2]  (2 is now LRU)
    tlb.insert(3, ppnOf(3));           // evict LRU=2 -> [3,1]
    EXPECT_TRUE(tlb.lookup(1, ppn));   // 1 survived
    EXPECT_FALSE(tlb.lookup(2, ppn));  // 2 evicted
    EXPECT_EQ(ppn, ppnOf(1));
}

TEST(LRU, UpdateExistingDoesNotGrowOrEvict) {
    AssociativeTLB tlb = makeTLB(2, "LRU");
    uint64_t ppn;
    tlb.insert(1, ppnOf(1));
    tlb.insert(2, ppnOf(2));
    tlb.insert(1, 777);                // update existing key, not a new entry
    EXPECT_EQ(tlb.getSize(), static_cast<size_t>(2));
    EXPECT_EQ(tlb.getEvictionCount(), static_cast<size_t>(0));
    EXPECT_TRUE(tlb.lookup(1, ppn));
    EXPECT_EQ(ppn, static_cast<uint64_t>(777));
}

// ============================================================================
// FIFO POLICY
// ============================================================================
TEST(FIFO, EvictsOldestIgnoringAccess) {
    AssociativeTLB tlb = makeTLB(2, "FIFO");
    uint64_t ppn;
    tlb.insert(1, ppnOf(1));           // queue: 1
    tlb.insert(2, ppnOf(2));           // queue: 1,2
    EXPECT_TRUE(tlb.lookup(1, ppn));   // access must NOT save 1 under FIFO
    tlb.insert(3, ppnOf(3));           // evict oldest=1
    EXPECT_FALSE(tlb.lookup(1, ppn));  // 1 gone despite being accessed
    EXPECT_TRUE(tlb.lookup(2, ppn));
    EXPECT_TRUE(tlb.lookup(3, ppn));
}

// ============================================================================
// RANDOM POLICY (deterministic via fixed seed; assert invariants, not identity)
// ============================================================================
TEST(Random, RespectsCapacityAndEvictsResident) {
    AssociativeTLB tlb = makeTLB(4, "RANDOM", 42);
    for (uint64_t v = 1; v <= 50; ++v) {
        tlb.insert(v, ppnOf(v));
        EXPECT_LE(tlb.getSize(), static_cast<size_t>(4));   // never exceeds capacity
    }
    EXPECT_EQ(tlb.getSize(), static_cast<size_t>(4));
    // Whatever 4 entries remain must be internally consistent (vpn->vpn*10).
    uint64_t ppn;
    int resident = 0;
    for (uint64_t v = 1; v <= 50; ++v) {
        if (tlb.lookup(v, ppn)) { EXPECT_EQ(ppn, ppnOf(v)); ++resident; }
    }
    EXPECT_EQ(resident, 4);
}

TEST(Random, SameSeedIsReproducible) {
    AssociativeTLB a = makeTLB(3, "RANDOM", 999);
    AssociativeTLB b = makeTLB(3, "RANDOM", 999);
    for (uint64_t v = 1; v <= 30; ++v) { a.insert(v, ppnOf(v)); b.insert(v, ppnOf(v)); }
    uint64_t pa, pb;
    for (uint64_t v = 1; v <= 30; ++v) {
        EXPECT_EQ(a.lookup(v, pa), b.lookup(v, pb));   // identical eviction decisions
    }
}

// ============================================================================
// GENERIC TLB SEMANTICS (applies to every policy)
// ============================================================================
TEST(TLB, MissThenHit) {
    AssociativeTLB tlb = makeTLB(4, "LRU");
    uint64_t ppn = 0;
    EXPECT_FALSE(tlb.lookup(42, ppn));     // cold miss
    tlb.insert(42, ppnOf(42));
    EXPECT_TRUE(tlb.lookup(42, ppn));      // now a hit
    EXPECT_EQ(ppn, ppnOf(42));
}

TEST(TLB, CapacityOneEdgeCase) {
    AssociativeTLB tlb = makeTLB(1, "LRU");
    uint64_t ppn;
    tlb.insert(5, ppnOf(5));
    EXPECT_TRUE(tlb.lookup(5, ppn));
    tlb.insert(6, ppnOf(6));               // single slot -> 5 evicted
    EXPECT_FALSE(tlb.lookup(5, ppn));
    EXPECT_TRUE(tlb.lookup(6, ppn));
    EXPECT_EQ(tlb.getSize(), static_cast<size_t>(1));
}

TEST(TLB, EvictionCountMatches) {
    AssociativeTLB tlb = makeTLB(3, "FIFO");
    for (uint64_t v = 1; v <= 10; ++v) tlb.insert(v, ppnOf(v));  // 10 inserts, cap 3
    EXPECT_EQ(tlb.getEvictionCount(), static_cast<size_t>(7));   // 10 - 3 = 7 evictions
    EXPECT_EQ(tlb.getSize(), static_cast<size_t>(3));
}

TEST(TLB, PolicyNameReported) {
    EXPECT_EQ(std::string(makeTLB(2, "LRU").getPolicyName()),    std::string("LRU"));
    EXPECT_EQ(std::string(makeTLB(2, "fifo").getPolicyName()),   std::string("FIFO"));
    EXPECT_EQ(std::string(makeTLB(2, "Random").getPolicyName()), std::string("RANDOM"));
}

// ============================================================================
// CROSS-CHECK: generic LRU TLB reproduces a hand-computed hit/miss trace,
// mirroring the behavior of the original DLL-based tlb_simulator.cpp.
// ============================================================================
TEST(CrossCheck, LruHitMissCountOnKnownTrace) {
    // Access trace of VPNs with capacity 2. Expected HIT/MISS worked out by hand:
    //   1 MISS [1]        2 MISS [2,1]     1 HIT  [1,2]
    //   3 MISS evict2 [3,1]   2 MISS evict1 [2,3]   3 HIT [3,2]
    const std::vector<uint64_t> trace = {1, 2, 1, 3, 2, 3};
    AssociativeTLB tlb = makeTLB(2, "LRU");
    int hits = 0, misses = 0;
    uint64_t ppn;
    for (uint64_t vpn : trace) {
        if (tlb.lookup(vpn, ppn)) { ++hits; }
        else { ++misses; tlb.insert(vpn, ppnOf(vpn)); }
    }
    EXPECT_EQ(hits, 2);
    EXPECT_EQ(misses, 4);
}

// ============================================================================
// ENTRY POINT
// ============================================================================
int main() {
    return RUN_ALL_TESTS();
}
