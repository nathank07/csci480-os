#pragma once
#include "cpu.hpp"
#include "memory.hpp"


struct PCB {

    CPU cpu;
    MemoryManager mmu;

    uint32_t time_quant = 0;
    uint32_t context_switches = 0;

    PCB(uint32_t pid, MemoryManager mmu) : cpu(pid, mmu.sp_pos()), mmu(std::move(mmu)) {}
};