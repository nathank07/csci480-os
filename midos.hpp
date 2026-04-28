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

        std::vector<uint32_t> maybe_page_addrs;
        auto mmu = page_ids.create_memory_manager(instructions, maybe_page_addrs, memory, [&](uint32_t swap_addr) -> uint32_t {
            uint32_t victim_idx = page_ids.next_free_page_idx();

            uint32_t victim_real_addr = victim_idx * MemoryManager::page_size;
            uint32_t victim_pid = page_ids.pages_in_use[victim_idx]->pid;

            memory.switch_real_and_swap_pages(victim_real_addr, swap_addr, MemoryManager::page_size);
            processes.change_pid_page_to(victim_pid, victim_real_addr, swap_addr);

            page_ids.pages_in_use[victim_idx] = Page{executing_pid};
            page_ids.real_pages_queue.push(victim_idx);
            return victim_real_addr;
        });

        if (!mmu) {
            std::cerr << "Out of memory (and swap) loading " << file_path << std::endl;
            return false;
        }

        for (auto& instr : instructions) {
            if (!mmu->write_instr(instr)) {
                std::cerr << "Failed to write instructions for " << file_path << std::endl;
                return false;
            }
        }

        auto pid = processes.add_to_priority_map(std::move(*mmu), 15);
        if (!pid) return false;

        for (auto addr : maybe_page_addrs) {
            page_ids.allocate(addr / 256, *pid, memory);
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

    void print_pages_in_use() {
        std::cout << std::dec << "\n";
        for (std::size_t i = 0; i < page_ids.size(); i++) {
            auto owner = page_ids.pages_in_use[i];
            if (!owner) {
                std::cout << '.';
            } else {
                // 0-9 -> '0'-'9', 10-35 -> 'a'-'z'
                int digit = owner->pid % 36;
                std::cout << static_cast<char>(digit < 10 ? '0' + digit : 'a' + digit - 10);
            }
            if ((i + 1) % 64 == 0) std::cout << "\n";
        }
        std::cout << "\n";
    }

    void print_memory_map() {
        uint32_t real_size = memory.in_memory.size();
        auto n = page_ids.size() / 3;  // real frames only

        // Build frame -> pid from actual page tables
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

        auto print_range = [&](std::size_t from, std::size_t to) {
            for (std::size_t i = from; i < to; i++) {
                auto& owner = frame_owner[i];
                if (!owner) {
                    std::cout << '.';
                } else {
                    int digit = *owner % 36;
                    std::cout << static_cast<char>(digit < 10 ? '0' + digit : 'a' + digit - 10);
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
            print_pages_in_use();
        }
    }

};
