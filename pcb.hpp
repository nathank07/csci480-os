#pragma once
#include "cpu.hpp"
#include "mmu.hpp"


struct PCB {

    CPU cpu;
    MemoryManager mmu;

    PCB(uint32_t pid, MemoryManager mmu) : cpu(pid, mmu.stack_begin(), mmu.stack_end()), mmu(std::move(mmu)) {}
};