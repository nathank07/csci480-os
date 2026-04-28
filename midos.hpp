#pragma once

#include "cpu.hpp"
#include "mmu.hpp"
#include "memory.hpp"
#include "pcb.hpp"
#include "instructions.hpp"
#include "pagemanager.hpp"
#include "processmanager.hpp"
#include <array>
#include <cstdint>
#include <set>
#include <fstream>
#include <stdexcept>
#include <string>
#include <regex>
#include <iostream>
#include <stack>
#include <queue>

class MidOS {

    Memory memory;
    PageManager page_ids;
    ProcessManager processes;
    uint8_t current_step_priority = 31;
    std::size_t current_step_process = 0;
    std::stack<std::function<void()>> priority_postpone_func;
    uint32_t executing_pid = 0;

public:

    MidOS(uint32_t mem_size = 32768)
        : memory(mem_size)
        , page_ids(mem_size / 256) {}

    std::size_t get_process_count() const { return processes.pids_in_use.size(); }

    bool load_file_into_memory(const std::string& file_path) {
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

        std::vector<std::pair<uint32_t, PageType>> maybe_page_addrs;
        auto mmu = page_ids.create_memory_manager(instructions, maybe_page_addrs, memory, [&](uint32_t swap_addr) -> uint32_t {
            uint32_t victim_idx = page_ids.next_free_page_idx();

            uint32_t victim_real_addr = victim_idx * MemoryManager::page_size;
            uint32_t victim_pid = page_ids.pages_in_use[victim_idx]->pid;

            memory.switch_real_and_swap_pages(victim_real_addr, swap_addr, MemoryManager::page_size);
            processes.change_pid_page_to(victim_pid, victim_real_addr, swap_addr);

            uint32_t swap_idx = swap_addr / MemoryManager::page_size;
            Page victim_page = *page_ids.pages_in_use[victim_idx];
            Page incoming_page = *page_ids.pages_in_use[swap_idx];
            page_ids.pages_in_use[swap_idx] = victim_page;
            page_ids.pages_in_use[victim_idx] = incoming_page;

            std::cout << "\033[31m" << "PF:" << victim_page.pid << "->" << incoming_page.pid << "\033[0m\n";

            page_ids.real_pages_queue.push(victim_idx);
            return victim_real_addr;
        });

        if (!mmu) {
            std::cerr << "Out of memory (and swap) loading " << file_path << std::endl;
            return false;
        }

        auto pid = processes.add_to_priority_map(std::move(*mmu), 15);
        if (!pid) return false;

        for (auto& [addr, type] : maybe_page_addrs) {
            page_ids.allocate(addr / 256, *pid, memory, type);
        }

        executing_pid = *pid;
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

    // void dump_memory(std::ostream& os) const {
    //     for (uint32_t i = 0; i < 256; ++i) {
    //         if (i > 0 && i % 9 == 0)
    //             os << '\n';
    //         os << std::hex << std::setfill('0') << std::setw(2)
    //            << static_cast<int>(memory[i]) << ' ';
    //     }
    // }


    void print_memory_map() {
        auto n = page_ids.size() / 3;  // real frames only

        // Build frame -> pid and frame -> type from actual page tables
        std::vector<std::optional<uint32_t>> frame_owner(page_ids.size(), std::nullopt);
        for (auto& vec : processes.priority_map) {
            for (auto& pcb : vec) {
                for (uint32_t phys : pcb.mmu.page_table) {
                    uint32_t frame = phys / MemoryManager::page_size;
                    if (frame < frame_owner.size())
                        frame_owner[frame] = pcb.cpu.get_pid();
                }
            }
        }

        auto ansi_for = [](PageType t) -> const char* {
            switch (t) {
                case PageType::Code:   return "\033[38;5;220m"; // golden yellow
                case PageType::Global: return "\033[32m"; // green
                case PageType::Heap:   return "\033[34m"; // blue
                case PageType::Stack:  return "\033[38;5;208m"; // orange
            }
            return "\033[0m";
        };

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

        std::cout << std::dec << "\n--- real memory ---\n";
        print_range(0, n);

        std::cout << "--- swap ---\n";
        print_range(n, page_ids.size());
    }

    bool step_process(std::istream& input = std::cin) {

        while (processes.priority_map[current_step_priority].empty() ||
            current_step_process >= processes.priority_map[current_step_priority].size()) {

            while (!priority_postpone_func.empty()) {
                priority_postpone_func.top()();
                priority_postpone_func.pop();
            }

            if(processes.pids_in_use.size() == 0) return false;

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
        executing_pid = pid;
        std::cout << std::dec << "Processing PID: " << pid << " <";

        auto quantum = 1000;
        auto ticks_begin = process.cpu.get_ticks();
        auto execution = process.cpu.execute(process.mmu, quantum, input);
        auto total_ticks = process.cpu.get_ticks() - ticks_begin;
        processes.incr_sleeping_processes(total_ticks);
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
            case CPU::ContextSwitch::QuantumExpired: {
                process.time_quant += 1;
                break;
            }
            case CPU::ContextSwitch::SleepSwitch: { break; }
            case CPU::ContextSwitch::IOSwitch: { break; }
            default: {
                throw std::runtime_error("Unknown context switch while executing CPU.");
            }
        }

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

};
