/**
 * ==============================================================================================
 * Project: Fully-Associative TLB Simulator with LRU Replacement & Page Table Integration
 * Description:
 *   - Simulates a fully-associative Translation Lookaside Buffer (TLB) in C++ to translate
 *     virtual addresses into corresponding physical memory locations.
 *   - Implements an optimal O(1) Least Recently Used (LRU) replacement policy using a
 *     Doubly Linked List (DLL) and a Hash Map (std::unordered_map).
 *   - Integrates Page Table translation logic to differentiate TLB hits and misses, handle
 *     page table walks on misses, and guarantee accurate physical address calculation.
 *
 * Compilation:
 *   g++ -O3 -std=c++17 tlb_simulator.cpp -o tlb_simulator
 *
 * Usage:
 *   ./tlb_simulator <PageTableFile> <TLBAccessesFile> <ReplacementPolicy> <Ways/Capacity> [StudentID]
 * Example:
 *   ./tlb_simulator PageTableFileNew5 TLBAccessesFileNew5 LRU 16 22115031
 * ==============================================================================================
 */

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <iomanip>
#include <cstdint>
#include <cstdlib>

// ============================================================================
// 1. DOUBLY LINKED LIST NODE FOR TLB ENTRY
// ============================================================================
/**
 * @struct TLBEntryNode
 * @brief Represents a single translation entry in the fully-associative TLB.
 *
 * Doubly linked list node structure that enables O(1) removal, splicing,
 * and insertion to maintain access order for the LRU policy.
 */
struct TLBEntryNode {
    uint64_t vpn;          // Key: Virtual Page Number
    uint64_t ppn;          // Value: Physical Page Number (or PFN)
    TLBEntryNode* prev;    // Pointer to previous node in LRU list
    TLBEntryNode* next;    // Pointer to next node in LRU list

    // Simple, intuitive constructor
    TLBEntryNode(uint64_t v, uint64_t p) {
        vpn = v;
        ppn = p;
        prev = nullptr;
        next = nullptr;
    }
};

// ============================================================================
// 2. FULLY-ASSOCIATIVE TLB WITH O(1) LRU REPLACEMENT POLICY
// ============================================================================
/**
 * @class FullyAssociativeTLB
 * @brief Manages TLB entries using a Doubly Linked List and Hash Map for O(1) LRU cache operations.
 *
 * Architecture:
 *   - Sentinel Nodes: 'head' (Most Recently Used - MRU) and 'tail' (Least Recently Used - LRU)
 *     sentinel nodes eliminate edge cases during insertion, deletion, and relocation.
 *   - Hash Map (std::unordered_map): Maps VPN -> TLBEntryNode* for O(1) average lookup time.
 *   - Doubly Linked List: Maintains temporal ordering of entries in O(1) per update:
 *       * Access (HIT): Unlink node and move directly to head (MRU).
 *       * Miss & Full: Evict node directly before tail (LRU), remove from map, insert new at head.
 */
class FullyAssociativeTLB {
private:
    size_t capacity;                                              // Maximum number of TLB entries (ways)
    std::unordered_map<uint64_t, TLBEntryNode*> lookup_table;     // O(1) lookup table for TLB entries
    TLBEntryNode* head;                                           // Sentinel head (MRU side)
    TLBEntryNode* tail;                                           // Sentinel tail (LRU side)
    size_t eviction_count;                                        // Cumulative number of LRU evictions

    /**
     * @brief Detaches a node from its current position in the doubly linked list.
     * Time Complexity: O(1)
     */
    void detachNode(TLBEntryNode* node) {
        node->prev->next = node->next;
        node->next->prev = node->prev;
    }

    /**
     * @brief Inserts a node immediately after the sentinel head (marking as MRU).
     * Time Complexity: O(1)
     */
    void insertAtHead(TLBEntryNode* node) {
        node->next = head->next;
        node->prev = head;
        head->next->prev = node;
        head->next = node;
    }

    /**
     * @brief Promotes an existing node to the head of the list (MRU).
     * Time Complexity: O(1)
     */
    void promoteToMRU(TLBEntryNode* node) {
        detachNode(node);
        insertAtHead(node);
    }

    /**
     * @brief Evicts the least recently used node (immediately before sentinel tail).
     * Time Complexity: O(1)
     * @return Pointer to evicted node (to be freed or recycled)
     */
    TLBEntryNode* evictLRUNode() {
        if (tail->prev == head) {
            return nullptr; // TLB is empty
        }
        TLBEntryNode* lru_node = tail->prev;
        detachNode(lru_node);
        return lru_node;
    }

public:
    /**
     * @brief Constructor initializing TLB capacity and dummy sentinel nodes.
     */
    explicit FullyAssociativeTLB(size_t ways)
        : capacity(ways), eviction_count(0) {
        head = new TLBEntryNode(0, 0);
        tail = new TLBEntryNode(0, 0);
        head->next = tail;
        tail->prev = head;
    }

    /**
     * @brief Destructor: Frees all allocated nodes to prevent memory leaks.
     */
    ~FullyAssociativeTLB() {
        clear();
        delete head;
        delete tail;
    }

    // Disable copy constructor and assignment to prevent shallow copy issues
    FullyAssociativeTLB(const FullyAssociativeTLB&) = delete;
    FullyAssociativeTLB& operator=(const FullyAssociativeTLB&) = delete;

    /**
     * @brief Look up a Virtual Page Number (VPN) in the TLB.
     *
     * If found (TLB Hit):
     *   - Updates LRU state by moving entry to MRU (head).
     *   - Writes translated PPN into `out_ppn`.
     *   - Returns true.
     * If not found (TLB Miss):
     *   - Returns false.
     *
     * Time Complexity: O(1) average.
     */
    bool lookup(uint64_t vpn, uint64_t& out_ppn) {
        auto it = lookup_table.find(vpn);
        if (it != lookup_table.end()) {
            TLBEntryNode* node = it->second;
            out_ppn = node->ppn;
            promoteToMRU(node); // Accessed: promote to MRU
            return true;        // TLB Hit
        }
        return false;           // TLB Miss
    }

    /**
     * @brief Inserts a new (VPN -> PPN) translation into the TLB upon a page table walk.
     *
     * If entry exists:
     *   - Updates PPN and promotes to MRU.
     * If entry is new:
     *   - If TLB is full, evicts the LRU entry (tail->prev) in O(1).
     *   - Creates new entry and inserts at head (MRU) in O(1).
     *
     * Time Complexity: O(1) average.
     */
    void insert(uint64_t vpn, uint64_t ppn) {
        auto it = lookup_table.find(vpn);
        if (it != lookup_table.end()) {
            TLBEntryNode* existing_node = it->second;
            existing_node->ppn = ppn;
            promoteToMRU(existing_node);
            return;
        }

        // Check if TLB is at maximum capacity
        if (lookup_table.size() >= capacity) {
            TLBEntryNode* lru_node = evictLRUNode();
            if (lru_node != nullptr) {
                lookup_table.erase(lru_node->vpn);
                delete lru_node;
                eviction_count++;
            }
        }

        // Allocate new node and place at MRU
        TLBEntryNode* new_node = new TLBEntryNode(vpn, ppn);
        insertAtHead(new_node);
        lookup_table[vpn] = new_node;
    }

    /**
     * @brief Clears all entries from the TLB.
     */
    void clear() {
        TLBEntryNode* current = head->next;
        while (current != tail) {
            TLBEntryNode* next_node = current->next;
            delete current;
            current = next_node;
        }
        head->next = tail;
        tail->prev = head;
        lookup_table.clear();
        eviction_count = 0;
    }

    [[nodiscard]] size_t getCapacity() const { return capacity; }
    [[nodiscard]] size_t getSize() const { return lookup_table.size(); }
    [[nodiscard]] size_t getEvictionCount() const { return eviction_count; }
};

// ============================================================================
// 3. PAGE TABLE MODULE
// ============================================================================
/**
 * @class PageTable
 * @brief Represents the main memory Page Table mapping VPN -> PFN/PPN.
 *
 * Loaded from file during initialization. Provides O(1) lookup during TLB misses.
 */
class PageTable {
private:
    std::unordered_map<uint64_t, uint64_t> table; // VPN -> PFN mapping

public:
    PageTable() = default;

    /**
     * @brief Loads the page table file.
     *
     * Handles file format:
     *   Line 1: Virtual Address Bits / metadata
     *   Line 2: Physical Address Bits / metadata
     *   Line 3: "VPN      PFN" header (flexible whitespace matching)
     *   Lines 4+: <VPN> <PFN> pairs
     */
    bool loadFromFile(const std::string& filename) {
        std::ifstream infile(filename);
        if (!infile.is_open()) {
            std::cerr << "[Error] Unable to open Page Table file: " << filename << "\n";
            return false;
        }

        std::string line;
        bool header_found = false;

        while (std::getline(infile, line)) {
            // Trim leading/trailing whitespace
            if (line.empty()) continue;

            if (!header_found) {
                // Check if this line is the "VPN PFN" header
                if (line.find("VPN") != std::string::npos && line.find("PFN") != std::string::npos) {
                    header_found = true;
                }
                continue;
            }

            // Read VPN and PFN pairs
            std::stringstream ss(line);
            uint64_t vpn, pfn;
            if (ss >> vpn >> pfn) {
                table[vpn] = pfn;
            }
        }

        infile.close();
        return true;
    }

    /**
     * @brief Looks up a VPN in the page table.
     * @return true if translation exists, false if Page Fault.
     */
    bool lookup(uint64_t vpn, uint64_t& out_pfn) const {
        auto it = table.find(vpn);
        if (it != table.end()) {
            out_pfn = it->second;
            return true;
        }
        return false;
    }

    [[nodiscard]] size_t getEntryCount() const { return table.size(); }
};

// ============================================================================
// 4. MEMORY MANAGEMENT UNIT (MMU) & TRANSLATION SIMULATOR
// ============================================================================
/**
 * @struct TranslationResult
 * @brief Holds the result of a single virtual address translation.
 */
struct TranslationResult {
    uint64_t virtual_address;
    uint64_t vpn;
    uint64_t offset;
    uint64_t ppn;
    uint64_t physical_address;
    bool is_hit;
};

/**
 * @class TLBSimulator
 * @brief Coordinates TLB lookups, page table walks, and address calculations.
 */
class TLBSimulator {
private:
    FullyAssociativeTLB tlb;
    PageTable page_table;
    uint64_t page_offset_bits;
    uint64_t page_size;
    uint64_t page_offset_mask;

    // Simulation metrics
    uint64_t total_accesses;
    uint64_t total_hits;
    uint64_t total_misses;

public:
    TLBSimulator(size_t associativity, const std::string& page_table_file)
        : tlb(associativity),
          page_offset_bits(0),
          page_size(0),
          page_offset_mask(0),
          total_accesses(0),
          total_hits(0),
          total_misses(0) {
        if (!page_table.loadFromFile(page_table_file)) {
            std::cerr << "[Fatal] Failed to initialize Page Table from " << page_table_file << "\n";
            std::exit(EXIT_FAILURE);
        }
    }

    /**
     * @brief Configures page offset bits and derives page size and mask.
     */
    void setPageOffsetBits(uint64_t bits) {
        page_offset_bits = bits;
        page_size = 1ULL << bits;
        page_offset_mask = page_size - 1;
    }

    /**
     * @brief Translates a single virtual address into a physical memory address.
     *
     * Step-by-step logic:
     *   1. Address Decomposition:
     *        VPN    = VA >> page_offset_bits  (or VA / page_size)
     *        Offset = VA & page_offset_mask   (or VA % page_size)
     *   2. TLB Lookup:
     *        Query fully-associative TLB with O(1) hash map + DLL.
     *   3. Differentiate Hit / Miss:
     *        - On HIT: Retrieve PPN directly from TLB, entry moved to MRU.
     *        - On MISS: Perform page table walk, fetch PPN, insert into TLB (evicting LRU if full).
     *   4. Physical Address Reconstruction:
     *        PA = (PPN << page_offset_bits) | Offset  (or PPN * page_size + Offset)
     */
    TranslationResult translate(uint64_t virtual_address) {
        total_accesses++;

        // 1. Decompose Virtual Address
        uint64_t vpn = virtual_address >> page_offset_bits;
        uint64_t offset = virtual_address & page_offset_mask;
        uint64_t ppn = 0;
        bool is_hit = false;

        // 2. Query TLB
        if (tlb.lookup(vpn, ppn)) {
            // TLB Hit
            is_hit = true;
            total_hits++;
        } else {
            // TLB Miss: Page Table Walk
            is_hit = false;
            total_misses++;

            if (!page_table.lookup(vpn, ppn)) {
                std::cerr << "[Warning] Page Fault! VPN " << vpn << " not found in Page Table!\n";
                ppn = 0;
            }

            // Insert into TLB (LRU replacement handles eviction automatically)
            tlb.insert(vpn, ppn);
        }

        // 3. Reconstruct Physical Address
        uint64_t physical_address = (ppn << page_offset_bits) | offset;

        return TranslationResult{virtual_address, vpn, offset, ppn, physical_address, is_hit};
    }

    // Metric accessors
    [[nodiscard]] uint64_t getTotalAccesses() const { return total_accesses; }
    [[nodiscard]] uint64_t getTotalHits() const { return total_hits; }
    [[nodiscard]] uint64_t getTotalMisses() const { return total_misses; }
    [[nodiscard]] double getHitRate() const {
        return total_accesses > 0 ? (100.0 * total_hits / total_accesses) : 0.0;
    }
    [[nodiscard]] double getMissRate() const {
        return total_accesses > 0 ? (100.0 * total_misses / total_accesses) : 0.0;
    }
    [[nodiscard]] size_t getTLBEvictions() const { return tlb.getEvictionCount(); }
};

// ============================================================================
// 5. HELPER UTILITIES
// ============================================================================
/**
 * @brief Strips ".txt" suffix if present to avoid filename concatenation issues.
 */
std::string stripTxtExtension(const std::string& filename) {
    if (filename.length() >= 4 && filename.substr(filename.length() - 4) == ".txt") {
        return filename.substr(0, filename.length() - 4);
    }
    return filename;
}

/**
 * @brief Ensures filename has ".txt" extension for file opening.
 */
std::string ensureTxtExtension(const std::string& filename) {
    if (filename.length() >= 4 && filename.substr(filename.length() - 4) == ".txt") {
        return filename;
    }
    return filename + ".txt";
}

// ============================================================================
// 6. MAIN SIMULATION ENTRY POINT
// ============================================================================
int main(int argc, char* argv[]) {
    // Expected arguments:
    // argv[1]: PageTableFile
    // argv[2]: TLBAccessesFile
    // argv[3]: ReplacementPolicy (e.g., LRU)
    // argv[4]: Associativity / Ways (e.g., 4, 8, 16, 32)
    // argv[5]: (Optional) Student ID / Roll Number prefix (default: 22115031)
    if (argc < 5) {
        std::cout << "Usage: " << argv[0] << " <PageTableFile> <TLBAccessesFile> <ReplacementPolicy> <Ways> [StudentID]\n";
        std::cout << "Example: " << argv[0] << " PageTableFileNew5 TLBAccessesFileNew5 LRU 16 22115031\n";
        return EXIT_FAILURE;
    }

    std::string pt_arg = argv[1];
    std::string va_arg = argv[2];
    std::string policy = argv[3];
    int ways = std::stoi(argv[4]);
    std::string student_id = (argc >= 6) ? argv[5] : "22115031";

    if (ways <= 0) {
        std::cerr << "[Error] Associativity / Ways must be a positive integer.\n";
        return EXIT_FAILURE;
    }

    // Clean filenames
    std::string pt_base = stripTxtExtension(pt_arg);
    std::string va_base = stripTxtExtension(va_arg);
    std::string pt_path = ensureTxtExtension(pt_arg);
    std::string va_path = ensureTxtExtension(va_arg);

    // Form output file name matching standard assignment specification:
    // e.g., 22115031_PageTableFileNew5_TLBAccessesFileNew5_LRU_16.txt
    std::string output_file = student_id + "_" + pt_base + "_" + va_base + "_" + policy + "_" + std::to_string(ways) + ".txt";

    std::cout << "========================================================\n";
    std::cout << "          FULLY-ASSOCIATIVE TLB SIMULATOR               \n";
    std::cout << "========================================================\n";
    std::cout << "Page Table File    : " << pt_path << "\n";
    std::cout << "TLB Accesses File  : " << va_path << "\n";
    std::cout << "Replacement Policy : " << policy << " (O(1) DLL + Map)\n";
    std::cout << "TLB Associativity  : " << ways << " entries\n";
    std::cout << "Output File        : " << output_file << "\n";
    std::cout << "--------------------------------------------------------\n";

    // Initialize Simulator
    TLBSimulator simulator(ways, pt_path);

    // Read TLB Accesses File
    std::ifstream va_stream(va_path);
    if (!va_stream.is_open()) {
        std::cerr << "[Error] Could not open virtual address accesses file: " << va_path << "\n";
        return EXIT_FAILURE;
    }

    // Line 1: Page Offset Bits
    uint64_t offset_bits = 0;
    if (!(va_stream >> offset_bits)) {
        std::cerr << "[Error] Failed to read page offset bits from " << va_path << "\n";
        return EXIT_FAILURE;
    }
    simulator.setPageOffsetBits(offset_bits);

    // Read virtual addresses into memory (safe dynamic loading)
    std::vector<uint64_t> virtual_addresses;
    uint64_t va_val;
    while (va_stream >> va_val) {
        virtual_addresses.push_back(va_val);
    }
    va_stream.close();

    std::cout << "Loaded " << virtual_addresses.size() << " memory accesses.\n";
    std::cout << "Simulating virtual-to-physical address translations...\n";

    // Run simulation and buffer trace results
    std::vector<std::string> trace_lines;
    trace_lines.reserve(virtual_addresses.size());

    for (uint64_t va : virtual_addresses) {
        TranslationResult result = simulator.translate(va);
        std::string status = result.is_hit ? "HIT" : "MISS";
        trace_lines.push_back(std::to_string(result.physical_address) + " " + status);
    }

    // Write output file in required format:
    // Header summary first, followed by each translated access trace.
    std::ofstream out_stream(output_file);
    if (!out_stream.is_open()) {
        std::cerr << "[Error] Could not create output file: " << output_file << "\n";
        return EXIT_FAILURE;
    }

    out_stream << "TOTAL_ACCESSES = " << simulator.getTotalAccesses() << "\n";
    out_stream << "TOTAL_MISSES = " << simulator.getTotalMisses() << "\n";
    out_stream << "TOTAL_HITS = " << simulator.getTotalHits() << "\n";

    for (const auto& line : trace_lines) {
        out_stream << line << "\n";
    }
    out_stream.close();

    // Display Terminal Summary
    std::cout << "--------------------------------------------------------\n";
    std::cout << "                  SIMULATION SUMMARY                    \n";
    std::cout << "--------------------------------------------------------\n";
    std::cout << "TOTAL_ACCESSES : " << simulator.getTotalAccesses() << "\n";
    std::cout << "TOTAL_HITS     : " << simulator.getTotalHits() << "\n";
    std::cout << "TOTAL_MISSES   : " << simulator.getTotalMisses() << "\n";
    std::cout << "HIT RATIO      : " << std::fixed << std::setprecision(2) << simulator.getHitRate() << " %\n";
    std::cout << "MISS RATIO     : " << std::fixed << std::setprecision(2) << simulator.getMissRate() << " %\n";
    std::cout << "TLB EVICTIONS  : " << simulator.getTLBEvictions() << "\n";
    std::cout << "Output saved to: " << output_file << "\n";
    std::cout << "========================================================\n";

    return EXIT_SUCCESS;
}
