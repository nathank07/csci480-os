#pragma once

#include "cpu.hpp"
#include "memory.hpp"
#include "pcb.hpp"
#include "instructions.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <fstream>
#include <stdexcept>
#include <string>
#include <regex>
#include <iostream>
#include <ranges>
#include <variant>
#include <stack>

class MidOS {

    struct Processes {
        std::array<std::vector<PCB>, 32> priority_map;
        std::set<uint32_t> pids_in_use;

        void kill_process(uint32_t pid, std::vector<bool>& pages_in_use) {

            std::cout << "Killing pid: " << pid << "\n";

            for (auto& vec : priority_map) {
                auto it = std::find_if(vec.begin(), vec.end(), [pid](const PCB& p) {
                    return p.cpu.get_pid() == pid;
                });

                if (it != vec.end()) {
                    for (auto addr : it->mmu.pages_used()) {
                        pages_in_use[addr] = false;
                    }
                    vec.erase(it);
                    pids_in_use.erase(pid);
                    return;
                }
            }
        }

        void change_priority(const PCB& pcb, uint8_t new_priority) {
            auto pid = pcb.cpu.get_pid();

            for (auto& vec : priority_map) {

                auto it = std::find_if(vec.begin(), vec.end(), [pid](const PCB& p) {
                    return p.cpu.get_pid() == pid;
                });

                if (it != vec.end()) {
                    auto moved = std::move(*it);
                    vec.erase(it);
                    priority_map[new_priority].push_back(std::move(moved));
                    return;
                }
            }
        }

        void incr_sleeping_processes(uint32_t ticks) {
            for (auto& vec : priority_map) {
                for (auto& process : vec) {
                    process.cpu.incr_sleep(ticks);
                }
            }
        }
        
        bool add_to_priority_map(MemoryManager&& mmu, uint8_t priority) {
            
            std::optional<uint32_t> lowest_pid = [&]() -> std::optional<uint32_t> {
                if (pids_in_use.empty())
                    return 0;
                uint32_t next = *pids_in_use.rbegin() + 1;
                if (next != 0) // didn't overflow
                    return next;
                for (uint32_t i = 0; i < UINT32_MAX; i++) {
                    if (!pids_in_use.contains(i))
                        return i;
                }
                return {};
            }();

            if (!lowest_pid) return false;

            std::cout << "Added pid: " << *lowest_pid << "\n";

            pids_in_use.insert(*lowest_pid);
            priority_map[priority].push_back(PCB(*lowest_pid, std::move(mmu)));
            return true;
        }

    };

    std::vector<uint8_t> memory;
    std::vector<bool> pages_in_use;
    Processes processes;

public:

    MidOS(uint32_t mem_size = 65536)
        : memory(mem_size, 0)
        , pages_in_use(mem_size / 256, false) {}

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

        uint32_t code_size = instructions.size() * 9;
        uint32_t code_pages = (code_size + 255) / 256;
        uint32_t global_pages = 2;
        uint32_t stack_pages = 2;
        uint32_t heap_pages = 4;
        uint32_t pages_required = code_pages + global_pages + stack_pages + heap_pages;

        auto free_indices = std::views::iota(0u, (uint32_t)pages_in_use.size())
            | std::views::filter([&](uint32_t i) { return !pages_in_use[i]; })
            | std::views::take(pages_required)
            | std::views::transform([](uint32_t i) { return i * 256; });

        std::vector<uint32_t> pages;
        std::ranges::copy(free_indices, std::back_inserter(pages));

        if (pages.size() < pages_required) {
            std::cerr << "Out of memory loading " << file_path << std::endl;
            return false;
        }

        for (auto addr : free_indices) {
            pages_in_use[addr / 256] = true;
        }

        uint32_t code_limit = code_pages * 256;
        uint32_t global_limit = global_pages * 256;
        uint32_t stack_limit = stack_pages * 256;
        MemoryManager mmu(memory, pages, code_limit, global_limit, stack_limit);

        for (auto& bytes : instructions) {
            auto result = mmu.write_instr(bytes);
            if (!result) {
                std::cerr << "Memory Error loading " << file_path << std::endl;
                return false;
            }
        }

        processes.add_to_priority_map(std::move(mmu), 15);

        return true;
    }

    void dump_memory(std::ostream& os) const {
        for (uint32_t i = 0; i < 256; ++i) {
            if (i > 0 && i % 9 == 0)
                os << '\n';
            os << std::hex << std::setfill('0') << std::setw(2)
               << static_cast<int>(memory[i]) << ' ';
        }
    }

    void run(std::istream& input = std::cin) {
        for (auto i = 31; i >= 0; i--) {
            // functions that modify the priority map and 
            // therefore can't be run while iterating
            std::stack<std::function<void()>> postpone_func;
            
            for (auto& process : processes.priority_map[i]) {

                // Wake check - since Indefinite returns std::nullopt
                // this is a perfectly good way to check if it's not asleep
                if (process.cpu.incr_sleep(0) != 0) continue;

                auto pid = process.cpu.get_pid();
                std::cout << "Processing PID: " << pid << " <";

                auto quantum = i + 1;
                auto ticks_begin = process.cpu.get_ticks();
                auto execution = process.cpu.execute(process.mmu, quantum, input);
                auto total_ticks = process.cpu.get_ticks() - ticks_begin;

                std::cout << ">\n";

                if (!execution) {
                    std::cout << "PID " << pid << " failed: " << execution.error() << "\n";
                    postpone_func.push([this, pid](){ processes.kill_process(pid, pages_in_use); });
                    continue;
                }

                auto result = execution->result;

                switch (result) {
                    case CPU::ContextSwitch::ProcessTerminated: {
                        postpone_func.push([this, pid](){ processes.kill_process(pid, pages_in_use); });
                        continue;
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
                    postpone_func.push([this, pcb_copy, priority](){
                        processes.change_priority(pcb_copy, priority);
                    });
                }
                
                processes.incr_sleeping_processes(total_ticks);
            }
            
            while (!postpone_func.empty()) {
                postpone_func.top()();
                postpone_func.pop();
            }
        }
    }
};

using DefaultMidOS = MidOS;
