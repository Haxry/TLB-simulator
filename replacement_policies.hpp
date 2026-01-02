/**
 * ==============================================================================================
 * File: replacement_policies.hpp
 * Purpose:
 *   Extends the TLB project with PLUGGABLE replacement policies behind a common interface,
 *   plus a generic policy-driven fully-associative TLB. The original tlb_simulator.cpp
 *   (hand-rolled O(1) LRU via DLL + map) is left untouched; this header demonstrates the
 *   Strategy pattern / open-closed principle so new policies can be added without touching
 *   the TLB code.
 *
 * Policies implemented:
 *   - LRUPolicy    : Least Recently Used          (O(1), list + map)
 *   - FIFOPolicy   : First In First Out            (O(1), list + map)
 *   - RandomPolicy : Random eviction              (O(1), vector + map + swap-remove)
 *
 * All three expose identical O(1)-average operations so the TLB treats them interchangeably.
 * ==============================================================================================
 */
#ifndef REPLACEMENT_POLICIES_HPP
#define REPLACEMENT_POLICIES_HPP

#include <cstdint>
#include <list>
#include <vector>
#include <unordered_map>
#include <random>
#include <string>
#include <memory>
#include <stdexcept>
#include <algorithm>
#include <cctype>

// ============================================================================
// 1. ABSTRACT REPLACEMENT POLICY INTERFACE
// ============================================================================
/**
 * @class ReplacementPolicy
 * @brief Strategy interface. The TLB owns the VPN->PPN map; the policy owns only
 *        the metadata needed to pick an eviction victim. This keeps the two concerns
 *        decoupled so a new policy is a new subclass, nothing else changes.
 *
 * Contract (the TLB calls these):
 *   onInsert(vpn)    - a brand-new VPN was just added to the TLB.
 *   onAccess(vpn)    - an existing VPN was hit (or re-inserted/updated).
 *   selectVictim()   - return the VPN that should be evicted (does NOT remove it).
 *   remove(vpn)      - drop a VPN from the policy's bookkeeping (called on eviction).
 */
class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;
    virtual void onInsert(uint64_t vpn) = 0;
    virtual void onAccess(uint64_t vpn) = 0;
    virtual uint64_t selectVictim() = 0;
    virtual void remove(uint64_t vpn) = 0;
    virtual const char* name() const = 0;
};

// ============================================================================
// 2. LRU  (Least Recently Used)  -- list + map, O(1)
// ============================================================================
class LRUPolicy : public ReplacementPolicy {
private:
    std::list<uint64_t> order;  // front = Most Recently Used, back = Least Recently Used
    std::unordered_map<uint64_t, std::list<uint64_t>::iterator> pos;

public:
    void onInsert(uint64_t vpn) override {
        order.push_front(vpn);
        pos[vpn] = order.begin();
    }
    void onAccess(uint64_t vpn) override {
        auto it = pos.find(vpn);
        if (it == pos.end()) return;
        order.erase(it->second);        // detach
        order.push_front(vpn);          // promote to MRU
        it->second = order.begin();
    }
    uint64_t selectVictim() override {
        if (order.empty()) throw std::logic_error("LRU selectVictim on empty policy");
        return order.back();            // LRU end
    }
    void remove(uint64_t vpn) override {
        auto it = pos.find(vpn);
        if (it == pos.end()) return;
        order.erase(it->second);
        pos.erase(it);
    }
    const char* name() const override { return "LRU"; }
};

// ============================================================================
// 3. FIFO  (First In, First Out)  -- list + map, O(1)
// ============================================================================
class FIFOPolicy : public ReplacementPolicy {
private:
    std::list<uint64_t> order;  // front = oldest insertion, back = newest
    std::unordered_map<uint64_t, std::list<uint64_t>::iterator> pos;

public:
    void onInsert(uint64_t vpn) override {
        order.push_back(vpn);
        pos[vpn] = std::prev(order.end());
    }
    // FIFO deliberately ignores accesses -- age is insertion order, not usage.
    void onAccess(uint64_t /*vpn*/) override {}
    uint64_t selectVictim() override {
        if (order.empty()) throw std::logic_error("FIFO selectVictim on empty policy");
        return order.front();
    }
    void remove(uint64_t vpn) override {
        auto it = pos.find(vpn);
        if (it == pos.end()) return;
        order.erase(it->second);
        pos.erase(it);
    }
    const char* name() const override { return "FIFO"; }
};

// ============================================================================
// 4. RANDOM  -- vector + map with swap-remove, O(1)
// ============================================================================
class RandomPolicy : public ReplacementPolicy {
private:
    std::vector<uint64_t> items;
    std::unordered_map<uint64_t, size_t> idx;   // vpn -> index in items
    std::mt19937_64 rng;

public:
    // Seedable so simulations/tests are reproducible.
    explicit RandomPolicy(uint64_t seed = 0x9E3779B97F4A7C15ULL) : rng(seed) {}

    void onInsert(uint64_t vpn) override {
        idx[vpn] = items.size();
        items.push_back(vpn);
    }
    void onAccess(uint64_t /*vpn*/) override {}
    uint64_t selectVictim() override {
        if (items.empty()) throw std::logic_error("Random selectVictim on empty policy");
        return items[rng() % items.size()];
    }
    void remove(uint64_t vpn) override {
        auto it = idx.find(vpn);
        if (it == idx.end()) return;
        size_t i = it->second;
        uint64_t last_vpn = items.back();
        items[i] = last_vpn;        // move last element into the hole
        idx[last_vpn] = i;
        items.pop_back();
        idx.erase(vpn);
    }
    const char* name() const override { return "RANDOM"; }
};

// ============================================================================
// 5. GENERIC POLICY-DRIVEN FULLY-ASSOCIATIVE TLB
// ============================================================================
/**
 * @class AssociativeTLB
 * @brief Same fully-associative behavior as the original, but the eviction decision
 *        is delegated to an injected ReplacementPolicy. The TLB code never changes
 *        when a new policy is introduced (open-closed principle).
 */
class AssociativeTLB {
private:
    size_t capacity;
    std::unordered_map<uint64_t, uint64_t> table;     // VPN -> PPN
    std::unique_ptr<ReplacementPolicy> policy;
    size_t eviction_count = 0;

public:
    AssociativeTLB(size_t ways, std::unique_ptr<ReplacementPolicy> pol)
        : capacity(ways), policy(std::move(pol)) {
        if (capacity == 0) throw std::invalid_argument("TLB capacity must be >= 1");
        if (!policy) throw std::invalid_argument("TLB requires a replacement policy");
    }

    /** O(1) average. Returns true on hit and writes the PPN. */
    bool lookup(uint64_t vpn, uint64_t& out_ppn) {
        auto it = table.find(vpn);
        if (it == table.end()) return false;       // miss
        out_ppn = it->second;
        policy->onAccess(vpn);
        return true;                                // hit
    }

    /** O(1) average. Inserts a translation, evicting a policy-chosen victim if full. */
    void insert(uint64_t vpn, uint64_t ppn) {
        auto it = table.find(vpn);
        if (it != table.end()) {                    // already present -> update + touch
            it->second = ppn;
            policy->onAccess(vpn);
            return;
        }
        if (table.size() >= capacity) {             // full -> evict
            uint64_t victim = policy->selectVictim();
            table.erase(victim);
            policy->remove(victim);
            ++eviction_count;
        }
        table[vpn] = ppn;
        policy->onInsert(vpn);
    }

    size_t getCapacity()      const { return capacity; }
    size_t getSize()          const { return table.size(); }
    size_t getEvictionCount() const { return eviction_count; }
    const char* getPolicyName() const { return policy->name(); }
};

// ============================================================================
// 6. POLICY FACTORY  (string -> policy object)
// ============================================================================
inline std::string toUpperCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

/** Returns nullptr for an unknown policy name. */
inline std::unique_ptr<ReplacementPolicy>
makePolicy(const std::string& policy_name, uint64_t random_seed = 0x9E3779B97F4A7C15ULL) {
    const std::string p = toUpperCopy(policy_name);
    if (p == "LRU")                           return std::make_unique<LRUPolicy>();
    if (p == "FIFO")                          return std::make_unique<FIFOPolicy>();
    if (p == "RANDOM" || p == "RAND")         return std::make_unique<RandomPolicy>(random_seed);
    return nullptr;
}

#endif // REPLACEMENT_POLICIES_HPP
