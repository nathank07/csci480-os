#pragma once

#include "cpu.hpp"
#include "faulthandler.hpp"
#include "mmu.hpp"
#include "memory.hpp"
#include "pcb.hpp"
#include "instructions.hpp"
#include "pager.hpp"
#include "processmanager.hpp"
#include <array>
#include <cstdint>
#include <set>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <regex>
#include <iostream>
#include <cassert>
#include <stack>

class MidOS {

    Memory memory;
    // Page sizes are determined by their offset bits - see mmu.hpp for more info
    uint8_t offset_bits;
    Pager page_ids;
    ProcessManager processes;
    uint8_t current_step_priority = 31;
    std::size_t current_step_process = 0;
    // See step_process()
    std::stack<std::function<void()>> priority_postpone_func;
    uint64_t page_faults_counter = 0;
    uint64_t quantum_consumed = 0;
    uint64_t context_switches_made = 0;
    uint64_t quantum;

public:

    MidOS(uint32_t mem_size = 1 << 13, uint8_t offset_bits = 8, uint64_t quantum = 2)
        : memory(mem_size) // Real memory PLUS swap, so 1 << 4 would be 16 + 32 size
        , offset_bits(offset_bits)
        , page_ids(mem_size >> offset_bits, offset_bits)
        , quantum(quantum)
    {
        assert(offset_bits >= 1 && offset_bits <= 31 && "offset_bits must be within the bounds of a 32 bit number");
        assert((1u << offset_bits) <= mem_size && "page size cannot exceed total memory size");
        // PIDs output directly to /pids so that output is easier to read.
        // Clean it out because there might be some from the last run, and
        // append is being used
        std::filesystem::remove_all("pids");
        std::filesystem::create_directory("pids");
    }

    std::size_t get_process_count() const { return processes.pids_in_use.size(); }

    // Loads a file into memory, by utilizing the MMU to write code bytes into
    // pages, and adds it as a valid process with an automatic priority of 15 
    bool load_file_into_memory(const std::string& file_path, 
                               uint32_t global_pages = 1, 
                               uint32_t heap_pages = 8, 
                               uint32_t stack_pages = 2) 
    {
        std::ifstream file(file_path);
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << file_path << std::endl;
            return false;
        }

        std::regex comment_re(R"(^\s*(?:;.*)?$)");
        std::string line;
        int line_num = 0;

        std::vector<std::array<uint8_t, 9>> instructions;

        while (std::getline(file, line)) {
            line_num++;

            if (std::regex_match(line, comment_re)) {
                continue;
            }

            auto instr = Instruction::parse_string(line);
            if (!instr) {
                std::cerr << "Line " << line_num << ": Syntax error: '" << line << "'" << std::endl;
                return false;
            }

            instructions.push_back(Instruction::to_bytes(*instr));
        }

        // Create and populate page addresses so that we can add it to the pid
        // list once it's allocated in memory
        std::vector<std::pair<uint32_t, PageType>> maybe_page_addrs;

        auto mmu = page_ids.create_memory_manager(
            instructions, maybe_page_addrs, offset_bits, memory, FaultHandler::counter(
            FaultHandler::Clock::handler(memory, processes, page_ids), page_faults_counter),
            FaultHandler::Clock::reader(page_ids),
            FaultHandler::Clock::writer(page_ids),
            global_pages, heap_pages, stack_pages
        );

        if (!mmu) {
            std::cerr << "Out of memory (and swap) loading " << file_path << std::endl;
            return false;
        }

        auto pid = processes.add_to_priority_map(std::move(*mmu), 15);
        if (!pid) return false;

        for (auto& [addr, type] : maybe_page_addrs) {
            page_ids.allocate(addr / page_ids.page_size(), *pid, memory, type);
        }

        // Pages are allocated in memory already, but the actual code blocks
        // are not written yet, so have the OS write into it
        auto& pcb = processes.priority_map[15].back();
        for (auto& instr : instructions) {
            if (!pcb.mmu.write_instr(instr)) {
                std::cerr << "Failed to write instructions for " << file_path << std::endl;
                processes.kill_process(*pid, page_ids);
                return false;
            }
        }

        return true;
    }

    void print_memory_map() {
        auto n = page_ids.size() / 3;  // real frames only

        // Build frame -> pid and frame -> type from actual page tables
        std::vector<std::optional<uint32_t>> frame_owner(page_ids.size(), std::nullopt);
        for (auto& vec : processes.priority_map) {
            for (auto& pcb : vec) {
                for (uint32_t phys : pcb.mmu.page_table) {
                    uint32_t frame = phys / pcb.mmu.page_size();
                    if (frame < frame_owner.size())
                        frame_owner[frame] = pcb.cpu.get_pid();
                }
            }
        }

        // Color each page with ANSI colors so it's easier to see what
        // exactly is getting swapped
        auto ansi_for = [](PageType t) -> const char* {
            switch (t) {
                case PageType::Code:   return "\033[38;5;220m"; // golden yellow
                case PageType::Global: return "\033[0;35m"; // purple
                case PageType::EmptyHeap:       return "\033[34m"; // blue
                case PageType::AllocatedHeap:   return "\033[0;32m"; // green
                case PageType::Stack:  return "\033[38;5;208m"; // orange
            }
            return "\033[0m";
        };

        // Uses 0-9, and letter numbering to differentiate pages
        auto print_range = [&](std::size_t from, std::size_t to) {
            for (std::size_t i = from; i < to; i++) {
                auto& owner = frame_owner[i];
                if (!owner) {
                    std::cout << '.';
                } else {
                    int digit = *owner % 36;
                    char c = digit < 10 ? '0' + digit : 'a' + digit - 10;
                    if (page_ids.pages_in_use[i]) {
                        std::cout << ansi_for(page_ids.pages_in_use[i]->type) << c << "\033[0m";
                    } else {
                        std::cout << c;
                    }
                }
                if ((i - from + 1) % 64 == 0) std::cout << "\n";
            }
            std::cout << "\n";
        };

        // Print header of what each color is so it's easier to read
        std::cout
          << ansi_for(PageType::Code) << "\nCode "
          << ansi_for(PageType::Global) << " Global "
          << ansi_for(PageType::EmptyHeap) << " Empty Heap "
          << ansi_for(PageType::AllocatedHeap) << " Allocated Heap "
          << ansi_for(PageType::Stack) << " Stack \n"
          << "\033[0m\n";

        print_range(0, n);
        std::cout << "\n";
        print_range(n, page_ids.size());
    }

    bool step_process(std::istream& input = std::cin) {

        // Clean up any terminated processes BEFORE doing any steps on the current priority
        // because otherwise, if we kill processes while it's still running, the looping
        // index will point to the wrong process or something that doesn't exist. 
        // Killed processes are added by adding any killed processes into the stack. 
        while (processes.priority_map[current_step_priority].empty() ||
            current_step_process >= processes.priority_map[current_step_priority].size()) {

            while (!priority_postpone_func.empty()) {
                priority_postpone_func.top()();
                priority_postpone_func.pop();
            }

            if(processes.pids_in_use.size() == 0) return false;

            // Round robin scheduling, keep looping until one non-empty process is found
            current_step_priority = (current_step_priority == 0) ? 31 : current_step_priority - 1;
            current_step_process = 0;
        }

        auto& process = processes.priority_map[current_step_priority][current_step_process];

        // Wake check - since Indefinite returns std::nullopt
        // this is a perfectly good way to check if it's not asleep
        if (process.cpu.incr_sleep(0) != 0) {
            current_step_process++;
            return true;
        }

        auto pid = process.cpu.get_pid();
        std::cout << std::dec << "Processing PID: " << pid << " <";

        // Output into pids/, and update any counters relating to consuming one
        // quantum cycle. Inbetween the square brackets will be page faults
        std::ofstream pid_out("pids/" + std::to_string(pid), std::ios::app);

        // Calculate ticks, because it might context switch early due to
        // termination, or IO switch. Therefore you should only count
        // ticks that actually happened rather than consuming a whole quantum cycle
        auto ticks_begin = process.cpu.get_ticks();
        auto execution = process.cpu.execute(process.mmu, quantum, input, pid_out);
        auto total_ticks = process.cpu.get_ticks() - ticks_begin;
        processes.incr_sleeping_processes(total_ticks);
        quantum_consumed += total_ticks;
        context_switches_made++;
        current_step_process++;

        std::cout << ">\n";

        if (!execution) {
            std::cout << std::dec << "PID " << pid << " failed: " << execution.error() << "\n";
            priority_postpone_func.push([this, pid](){ processes.kill_process(pid, page_ids); });
            return true;
        }

        auto result = execution->result;

        switch (result) {
            case CPU::ContextSwitch::ProcessTerminated: {
                priority_postpone_func.push([this, pid](){ processes.kill_process(pid, page_ids); });
                return true;
            }
            case CPU::ContextSwitch::QuantumExpired: { break; }
            case CPU::ContextSwitch::SleepSwitch: { break; }
            case CPU::ContextSwitch::IOSwitch: { break; }
            default: {
                throw std::runtime_error("Unknown context switch while executing CPU.");
            }
        }

        // Processes can change their own priority through the ISA
        if (execution->new_priority) {
            auto pcb_copy = process;
            auto priority = *(execution->new_priority);
            priority_postpone_func.push([this, pcb_copy, priority](){
                processes.change_priority(pcb_copy, priority);
            });
        }

        return true;
    }

    void run(std::istream& input = std::cin) {
        while (step_process(input)) {
            print_memory_map();
        }
    }

    uint64_t page_faults() {
        return page_faults_counter;
    }

    uint64_t context_switches() {
        return context_switches_made;
    }

    uint64_t quantum_consumed_total() {
        return quantum_consumed;
    }

};
