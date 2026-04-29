#pragma once
#include "cpu.hpp"
#include "mmu.hpp"


struct PCB {

    CPU cpu;
    MemoryManager mmu;

    PCB(uint32_t pid, MemoryManager mmu) : cpu(pid, mmu.sp_pos()), mmu(std::move(mmu)) {}
};