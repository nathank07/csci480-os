#include "cpu.hpp"
#include "memory.hpp"


struct PCB {

    enum class ProcessState {
        New, Ready, Running, WaitingAsleep, 
        WaitingOnLock, WaitingOnEvent, Terminated
    };

    CPU cpu;
    MemoryManager mem;
    ProcessState state = ProcessState::New;

    uint32_t priority = 16;
    uint32_t time_quant = 0;
    uint32_t context_switches = 0;

    PCB(MemoryManager mem) : mem(std::move(mem)) {}
};