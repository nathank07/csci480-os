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

class MidOS {

    struct Processes {
        std::array<std::vector<PCB>, 32> priority_map;
        // this can be derived from priority_map + sleeping_pids, 
        // but it makes searching more convenient and efficient
        std::set<uint32_t> pids_in_use;
        std::set<PCB> sleeping_pids;

        void kill_process(uint32_t pid) {

            for (auto& vec : priority_map) {
                
                auto it = std::find_if(vec.begin(), vec.end(), [pid](const PCB& p) {
                    return p.cpu.get_pid() == pid;
                });

                if (it != vec.end()) {
                    vec.erase(it);
                    return;  
                }
            }

            
            auto it = std::find_if(sleeping_pids.begin(), sleeping_pids.end(), [pid](const PCB& p) {
                return p.cpu.get_pid() == pid;
            });

            if (it != sleeping_pids.end()) {
                sleeping_pids.erase(it); 
            }

            pids_in_use.erase(pid);
        }

        
        void add_to_sleeping_pids(PCB pcb) {
            sleeping_pids.insert(pcb);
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

            pids_in_use.insert(*lowest_pid);
            priority_map[15].push_back(PCB(*lowest_pid, std::move(mmu)));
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
        uint32_t global_pages = 16;
        uint32_t stack_pages = 16;
        uint32_t heap_pages = 32;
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

        MemoryManager mmu(memory, pages);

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
        for (auto i = 0; i < 32; i++) {
            for (auto& process : processes.priority_map[i]) {

                auto execution = process.cpu.execute(process.mmu, i, input);

                if (!execution) {
                    processes.kill_process(process.cpu.get_pid());
                    continue;
                }

                auto result = execution->result;

                switch (result) {
                    case CPU::ContextSwitch::ProcessTerminated: {
                        processes.kill_process(process.cpu.get_pid());
                        continue;
                    }
                    case CPU::ContextSwitch::QuantumExpired: {
                        process.time_quant += 1;
                        break;
                    }
                    case CPU::ContextSwitch::SleepSwitch: {
                        processes.add_to_sleeping_pids(process);
                        break;
                    }
                    case CPU::ContextSwitch::IOSwitch: { break; }
                    default: {
                        throw std::runtime_error("Unknown context switch while executing CPU.");  
                    }
                }
                
                
            }
        }
    }
};

using DefaultMidOS = MidOS;
