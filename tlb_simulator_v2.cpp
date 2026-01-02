/**
 * ==============================================================================================
 * File: tlb_simulator_v2.cpp
 * Purpose:
 *   Enhanced TLB simulator that reuses the SAME input/output file formats as the original
 *   tlb_simulator.cpp, but supports multiple pluggable replacement policies via the
 *   Strategy pattern in replacement_policies.hpp. The original file is left untouched.
 *
 * Supported policies (argv[3]): LRU | FIFO | RANDOM
 *
 * Compilation:
 *   g++ -O3 -std=c++17 tlb_simulator_v2.cpp -o tlb_simulator_v2        (or: make)
 *
 * Usage:
 *   ./tlb_simulator_v2 <PageTableFile> <TLBAccessesFile> <Policy> <Ways> [StudentID] [Seed]
 * Example:
 *   ./tlb_simulator_v2 PageTableFileNew5 TLBAccessesFileNew5 FIFO 16 22115031
 * ==============================================================================================
 */
#include "replacement_policies.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <iomanip>
#include <cstdint>
#include <cstdlib>

// ----------------------------------------------------------------------------
// Page Table: VPN -> PFN loaded from file (O(1) lookup), identical format to original.
// ----------------------------------------------------------------------------
class PageTable {
private:
    std::unordered_map<uint64_t, uint64_t> table;
public:
    bool loadFromFile(const std::string& filename) {
        std::ifstream infile(filename);
        if (!infile.is_open()) {
            std::cerr << "[Error] Unable to open Page Table file: " << filename << "\n";
            return false;
        }
        std::string line;
        bool header_found = false;
        while (std::getline(infile, line)) {
            if (line.empty()) continue;
            if (!header_found) {
                if (line.find("VPN") != std::string::npos && line.find("PFN") != std::string::npos)
                    header_found = true;
                continue;
            }
            std::stringstream ss(line);
            uint64_t vpn, pfn;
            if (ss >> vpn >> pfn) table[vpn] = pfn;
        }
        return true;
    }
    bool lookup(uint64_t vpn, uint64_t& out_pfn) const {
        auto it = table.find(vpn);
        if (it == table.end()) return false;
        out_pfn = it->second;
        return true;
    }
    size_t getEntryCount() const { return table.size(); }
};

// ----------------------------------------------------------------------------
// Filename helpers (mirror the original simulator).
// ----------------------------------------------------------------------------
static std::string stripTxt(const std::string& f) {
    if (f.size() >= 4 && f.substr(f.size() - 4) == ".txt") return f.substr(0, f.size() - 4);
    return f;
}
static std::string ensureTxt(const std::string& f) {
    if (f.size() >= 4 && f.substr(f.size() - 4) == ".txt") return f;
    return f + ".txt";
}

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cout << "Usage: " << argv[0]
                  << " <PageTableFile> <TLBAccessesFile> <Policy> <Ways> [StudentID] [Seed]\n";
        std::cout << "Policies: LRU | FIFO | RANDOM\n";
        std::cout << "Example: " << argv[0]
                  << " PageTableFileNew5 TLBAccessesFileNew5 FIFO 16 22115031\n";
        return EXIT_FAILURE;
    }

    const std::string pt_arg = argv[1];
    const std::string va_arg = argv[2];
    const std::string policy = argv[3];
    const int ways = std::stoi(argv[4]);
    const std::string student_id = (argc >= 6) ? argv[5] : "22115031";
    const uint64_t seed = (argc >= 7) ? std::stoull(argv[6]) : 0x9E3779B97F4A7C15ULL;

    if (ways <= 0) { std::cerr << "[Error] Ways must be a positive integer.\n"; return EXIT_FAILURE; }

    auto pol = makePolicy(policy, seed);
    if (!pol) {
        std::cerr << "[Error] Unknown policy '" << policy << "'. Use LRU | FIFO | RANDOM.\n";
        return EXIT_FAILURE;
    }

    const std::string pt_path = ensureTxt(pt_arg);
    const std::string va_path = ensureTxt(va_arg);
    const std::string output_file = student_id + "_" + stripTxt(pt_arg) + "_" +
                                    stripTxt(va_arg) + "_" + toUpperCopy(policy) + "_" +
                                    std::to_string(ways) + ".txt";

    // Load page table.
    PageTable page_table;
    if (!page_table.loadFromFile(pt_path)) return EXIT_FAILURE;

    // Open access trace: first token is page-offset bits.
    std::ifstream va_stream(va_path);
    if (!va_stream.is_open()) { std::cerr << "[Error] Cannot open " << va_path << "\n"; return EXIT_FAILURE; }
    uint64_t offset_bits = 0;
    if (!(va_stream >> offset_bits)) { std::cerr << "[Error] Bad offset bits in " << va_path << "\n"; return EXIT_FAILURE; }
    const uint64_t offset_mask = (1ULL << offset_bits) - 1;

    std::vector<uint64_t> virtual_addresses;
    uint64_t v;
    while (va_stream >> v) virtual_addresses.push_back(v);

    std::cout << "========================================================\n";
    std::cout << "        FULLY-ASSOCIATIVE TLB SIMULATOR (v2)            \n";
    std::cout << "========================================================\n";
    std::cout << "Policy        : " << toUpperCopy(policy) << "\n";
    std::cout << "Ways/Capacity : " << ways << "\n";
    std::cout << "Accesses      : " << virtual_addresses.size() << "\n";
    std::cout << "Output File   : " << output_file << "\n";
    std::cout << "--------------------------------------------------------\n";

    // Run simulation.
    AssociativeTLB tlb(static_cast<size_t>(ways), std::move(pol));
    uint64_t total = 0, hits = 0, misses = 0;
    std::vector<std::string> trace;
    trace.reserve(virtual_addresses.size());

    for (uint64_t va : virtual_addresses) {
        ++total;
        const uint64_t vpn = va >> offset_bits;
        const uint64_t offset = va & offset_mask;
        uint64_t ppn = 0;
        bool hit = tlb.lookup(vpn, ppn);
        if (hit) {
            ++hits;
        } else {
            ++misses;
            if (!page_table.lookup(vpn, ppn)) {
                std::cerr << "[Warning] Page Fault! VPN " << vpn << " not in page table.\n";
                ppn = 0;
            }
            tlb.insert(vpn, ppn);
        }
        const uint64_t pa = (ppn << offset_bits) | offset;
        trace.push_back(std::to_string(pa) + (hit ? " HIT" : " MISS"));
    }

    // Write output (same header + per-access format as the original).
    std::ofstream out(output_file);
    if (!out.is_open()) { std::cerr << "[Error] Cannot create " << output_file << "\n"; return EXIT_FAILURE; }
    out << "TOTAL_ACCESSES = " << total << "\n";
    out << "TOTAL_MISSES = " << misses << "\n";
    out << "TOTAL_HITS = " << hits << "\n";
    for (const auto& line : trace) out << line << "\n";

    const double hit_ratio = total ? (100.0 * static_cast<double>(hits) / static_cast<double>(total)) : 0.0;
    std::cout << "TOTAL_ACCESSES : " << total << "\n";
    std::cout << "TOTAL_HITS     : " << hits << "\n";
    std::cout << "TOTAL_MISSES   : " << misses << "\n";
    std::cout << "HIT RATIO      : " << std::fixed << std::setprecision(2) << hit_ratio << " %\n";
    std::cout << "TLB EVICTIONS  : " << tlb.getEvictionCount() << "\n";
    std::cout << "========================================================\n";
    return EXIT_SUCCESS;
}
