# Fully-Associative TLB Simulator in C++ (O(1) LRU & Page Table Integration)

A high-performance, modular C++ simulator of a **Fully-Associative Translation Lookaside Buffer (TLB)** implementing an optimal $O(1)$ **Least Recently Used (LRU)** replacement policy using a **Doubly Linked List** and **Hash Map**, integrated with a multi-entry **Page Table** to model virtual-to-physical address translation in modern operating systems and computer architectures.

---

## 🎯 Direct Alignment with Resume Highlights

- **Simulated a fully-associative TLB in C++ to translate virtual addresses into corresponding physical memory locations.**
- **Implemented LRU replacement policy using a Doubly Linked List and Hash Map to manage TLB entries in $O(1)$ time and reduce page lookup latency on TLB misses.**
- **Integrated page table logic to differentiate TLB hits and misses and ensure accurate physical address translation.**

---

## 🏗️ System Architecture & Translation Workflow

```
                        +---------------------------+
                        |  Virtual Address (VA)     |
                        +-------------+-------------+
                        | VPN (Bits)  | Offset(Bits)|
                        +------+------+------+------+
                               |             |
                               v             |
                     +-------------------+   |
                     | Fully-Associative |   |
                     |    TLB Lookup     |   |
                     +---------+---------+   |
                               |             |
                     +---------+---------+   |
                     |                   |   |
             [HIT]   v                   v   | [MISS]
      +----------------------+   +-----------------------+
      | Retrieve PPN from    |   | Page Table Walk (Mem) |
      | TLB & promote to MRU |   | Lookup VPN -> PPN     |
      +----------+-----------+   +-----------+-----------+
                 |                           |
                 |               +-----------v-----------+
                 |               | Insert into TLB       |
                 |               | (Evict LRU if full)   |
                 |               +-----------+-----------+
                 |                           |
                 +-------------+-------------+
                               |
                               v  PPN
                        +------+------+------+------+
                        | PPN (Bits)  | Offset(Bits)|
                        +-------------+-------------+
                        |   Physical Address (PA)   |
                        +---------------------------+
```

---

## ⚡ Data Structures: Why Doubly Linked List + Hash Map ($O(1)$)?

A naive implementation of a fully-associative TLB scans an array of $K$ ways on every lookup and updates age counters ($O(K)$ per access), followed by a linear scan of $N$ page table entries on misses ($O(N)$).

By decoupling **indexing** from **ordering**:
1. **Hash Map (`std::unordered_map<uint64_t, TLBEntryNode*>`):**
   - Maps `VPN` $\to$ Pointer to DLL Node in $O(1)$ average time.
2. **Doubly Linked List with Sentinel Head & Tail:**
   - **Head (`head->next`)** = Most Recently Used (MRU) entry.
   - **Tail (`tail->prev`)** = Least Recently Used (LRU) entry.
   - Detaching any node and splicing it to the head takes strictly $O(1)$ pointer operations.
   - Evicting the LRU entry when capacity is reached takes strictly $O(1)$ time without traversing the list.

### Complexity Comparison:

| Operation | Naive Array Counter Approach | Our Doubly Linked List + Map Approach |
| :--- | :--- | :--- |
| **TLB Lookup (Hit)** | $O(K)$ linear scan | **$O(1)$** hash table lookup |
| **LRU State Update** | $O(K)$ iteration over all ways | **$O(1)$** pointer relinking to MRU |
| **LRU Eviction (Full)** | $O(K)$ scan for maximum counter | **$O(1)$** unlink `tail->prev` |
| **Page Table Lookup (Miss)** | $O(N)$ linear scan of entries | **$O(1)$** hash table lookup |
| **Memory Buffer Safety** | Vulnerable to fixed array overflow | Dynamic allocation, zero overflow risk |

---

## 📁 Project Structure

```
.
├── tlb_simulator.cpp      # Production C++ implementation (C++17/20)
├── verify_tlb.py          # Python verification & benchmarking script
├── PageTableFileNew5.txt  # Input: Page Table mappings (VPN -> PFN)
├── TLBAccessesFileNew5.txt# Input: Page offset bits + virtual address trace
├── README.md              # Project documentation & interview guide
└── 22115031_...txt        # Generated simulation output trace & statistics
```

---

## 🚀 Compilation & Execution

### 1. Compile C++ Simulator
```bash
# Using GCC / Clang
g++ -O3 -std=c++17 tlb_simulator.cpp -o tlb_simulator

# Or with MSVC on Windows
cl /EHsc /O2 /std:c++17 tlb_simulator.cpp
```

### 2. Run the Simulator
```bash
./tlb_simulator <PageTableFile> <TLBAccessesFile> <ReplacementPolicy> <Ways> [StudentID]
```

#### Example:
```bash
./tlb_simulator PageTableFileNew5 TLBAccessesFileNew5 LRU 16 22115031
```

### Output File Format:
The simulator writes to `{StudentID}_{PageTableFile}_{TLBAccessesFile}_{Policy}_{Ways}.txt`:
```
TOTAL_ACCESSES = 9000
TOTAL_MISSES = 8981
TOTAL_HITS = 19
6219425 MISS
2953404 MISS
...
4036723 HIT
...
```

---

## 📊 Experimental Results (Impact of Associativity)

Running the simulator across varying TLB capacities (ways) demonstrates the diminishing-returns curve of cache associativity:

| Ways / Capacity | Total Accesses | Hits | Misses | Hit Ratio | Evictions |
| :---: | :---: | :---: | :---: | :---: | :---: |
| **4** | 9,000 | 2 | 8,998 | 0.02% | 8,994 |
| **8** | 9,000 | 9 | 8,991 | 0.10% | 8,983 |
| **16** | 9,000 | 19 | 8,981 | 0.21% | 8,965 |
| **32** | 9,000 | 39 | 8,961 | 0.43% | 8,929 |
| **64** | 9,000 | 89 | 8,911 | 0.99% | 8,847 |
| **128** | 9,000 | 197 | 8,803 | 2.19% | 8,675 |

---

## 💡 Technical Interview Q&A (Tailored to Your Resume)

### Q1: What is a Fully-Associative TLB, and how does it differ from Direct-Mapped or Set-Associative?
> **Answer:** In a fully-associative TLB, any virtual page number (VPN) can reside in any TLB slot/way. This eliminates conflict misses completely, leaving only capacity and compulsory (cold) misses. In contrast, direct-mapped TLBs map each VPN to exactly one slot (causing high conflict misses), while set-associative TLBs divide entries into sets. Fully-associative caches are ideal for TLBs because translation latency is critical and TLB capacities are relatively small (e.g., 16 to 128 entries).

### Q2: Why did you choose a Doubly Linked List + Map instead of a timestamp/counter array?
> **Answer:** An array of counters or timestamps requires updating every single entry on every access to increment age counters, resulting in $O(K)$ time complexity per hit and miss (where $K$ is associativity). By using a Doubly Linked List combined with a Hash Map, we achieve true $O(1)$ time complexity for both lookup, MRU promotion, and LRU eviction:
> - The Hash Map provides $O(1)$ node lookup by VPN.
> - The Doubly Linked List allows $O(1)$ removal and insertion at the head (MRU) and tail (LRU) using dummy sentinel nodes.

### Q3: What happens on a TLB miss versus a Page Fault?
> **Answer:** 
> - **TLB Miss:** The hardware MMU (or OS in software-managed TLBs) looks up the translation in the in-memory Page Table (a "Page Table Walk"). If the page table entry is present and valid, the physical frame number is retrieved, loaded into the TLB (evicting the LRU entry if full), and the instruction proceeds.
> - **Page Fault:** The page table itself does not have a valid mapping in physical RAM (the page is either on disk swap space, unmapped, or protection violation). This generates a hardware exception/interrupt, transferring control to the OS kernel page fault handler to read the page from disk into a physical frame.
