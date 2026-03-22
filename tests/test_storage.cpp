#include <iostream>
#include <cassert>
#include "../include/kvstore/Arena.h"

void test_arena() {
    kvstore::Arena arena;
    char* a = arena.Allocate(10);
    char* b = arena.Allocate(20);
    assert(a != nullptr);
    assert(b != nullptr);
    assert(arena.MemoryUsage() > 0);
    
    char* c = arena.AllocateAligned(100);
    assert(reinterpret_cast<uintptr_t>(c) % 8 == 0);
    
    // Large allocation
    char* d = arena.Allocate(5000);
    assert(d != nullptr);
    std::cout << "Arena tests passed.\n";
}

int main() {
    std::cout << "Running Storage Tests...\n";
    test_arena();
    return 0;
}
