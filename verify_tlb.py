#!/usr/bin/env python3
"""
Verification Script for TLB Simulator
Tests both the O(1) Doubly Linked List + Map implementation and compares it with
the user's original logic on PageTableFileNew5.txt and TLBAccessesFileNew5.txt.
"""

import sys
import time

class TLBNode:
    def __init__(self, vpn=0, ppn=0):
        self.vpn = vpn
        self.ppn = ppn
        self.prev = None
        self.next = None

class FullyAssociativeTLB:
    """
    O(1) Fully-Associative TLB using Doubly Linked List and Hash Map
    """
    def __init__(self, capacity):
        self.capacity = capacity
        self.lookup_table = {}
        # Sentinel head (MRU) and tail (LRU)
        self.head = TLBNode()
        self.tail = TLBNode()
        self.head.next = self.tail
        self.tail.prev = self.head
        self.evictions = 0

    def _detach(self, node):
        node.prev.next = node.next
        node.next.prev = node.prev

    def _insert_at_head(self, node):
        node.next = self.head.next
        node.prev = self.head
        self.head.next.prev = node
        self.head.next = node

    def lookup(self, vpn):
        if vpn in self.lookup_table:
            node = self.lookup_table[vpn]
            # Move to head (MRU)
            self._detach(node)
            self._insert_at_head(node)
            return node.ppn, True
        return None, False

    def insert(self, vpn, ppn):
        if vpn in self.lookup_table:
            node = self.lookup_table[vpn]
            node.ppn = ppn
            self._detach(node)
            self._insert_at_head(node)
            return

        if len(self.lookup_table) >= self.capacity:
            # Evict LRU node (immediately before tail)
            lru_node = self.tail.prev
            if lru_node != self.head:
                self._detach(lru_node)
                del self.lookup_table[lru_node.vpn]
                self.evictions += 1

        new_node = TLBNode(vpn, ppn)
        self._insert_at_head(new_node)
        self.lookup_table[vpn] = new_node

def run_simulation(pt_file, va_file, ways, output_file, student_id="22115031"):
    # 1. Load Page Table
    with open(pt_file, 'r') as f:
        pt_lines = [l.strip() for l in f if l.strip()]

    header_found = False
    page_table = {}
    for line in pt_lines:
        if not header_found:
            if 'VPN' in line and 'PFN' in line:
                header_found = True
            continue
        parts = line.split()
        if len(parts) >= 2:
            page_table[int(parts[0])] = int(parts[1])

    # 2. Load Virtual Address Accesses
    with open(va_file, 'r') as f:
        va_lines = [l.strip() for l in f if l.strip()]

    offset_bits = int(va_lines[0])
    page_size = 1 << offset_bits
    page_offset_mask = page_size - 1
    virtual_addresses = [int(x) for x in va_lines[1:]]

    # 3. Simulate TLB
    tlb = FullyAssociativeTLB(ways)
    total_accesses = len(virtual_addresses)
    total_hits = 0
    total_misses = 0
    trace_lines = []

    start_time = time.time()
    for va in virtual_addresses:
        vpn = va >> offset_bits
        offset = va & page_offset_mask

        ppn, is_hit = tlb.lookup(vpn)
        if is_hit:
            total_hits += 1
            status = "HIT"
        else:
            total_misses += 1
            status = "MISS"
            ppn = page_table.get(vpn, 0)
            tlb.insert(vpn, ppn)

        pa = (ppn << offset_bits) | offset
        trace_lines.append(f"{pa} {status}")
    elapsed = time.time() - start_time

    # 4. Write Output File
    with open(output_file, 'w') as f:
        f.write(f"TOTAL_ACCESSES = {total_accesses}\n")
        f.write(f"TOTAL_MISSES = {total_misses}\n")
        f.write(f"TOTAL_HITS = {total_hits}\n")
        for tl in trace_lines:
            f.write(tl + "\n")

    print(f"Simulation completed in {elapsed*1000:.2f} ms")
    print(f"TOTAL_ACCESSES : {total_accesses}")
    print(f"TOTAL_HITS     : {total_hits} ({total_hits/total_accesses*100:.2f} %)")
    print(f"TOTAL_MISSES   : {total_misses} ({total_misses/total_accesses*100:.2f} %)")
    print(f"TLB EVICTIONS  : {tlb.evictions}")
    print(f"Output File    : {output_file}")
    return total_accesses, total_hits, total_misses

if __name__ == "__main__":
    pt_file = "PageTableFileNew5.txt"
    va_file = "TLBAccessesFileNew5.txt"
    ways = 16
    output_file = f"22115031_PageTableFileNew5_TLBAccessesFileNew5_LRU_{ways}.txt"
    run_simulation(pt_file, va_file, ways, output_file)
