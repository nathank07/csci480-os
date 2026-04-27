#pragma once

#include "cpu.hpp"
#include "mmu.hpp"
#include "pcb.hpp"
#include "instructions.hpp"
#include "page.hpp"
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
#include <queue>

class MidOS {

    struct PageTable {
        std::vector<std::optional<Page>> owner;
        std::queue<Page> in_mem_pages;

        PageTable(std::size_t num_pages)
            : owner(num_pages, std::nullopt) {}

        std::size_t size() const { return owner.size(); }

        bool is_free(std::size_t i) const { 
            return owner[i] == std::nullopt; 
        }

        void allocate(std::size_t i, uint32_t pid) {
            owner[i] = Page{pid};
        }

        void free(std::size_t i) {
            owner[i] = std::nullopt;
        }
    };

    struct Processes {
        std::array<std::vector<PCB>, 32> priority_map;
        std::set<uint32_t> pids_in_use;

        void kill_process(uint32_t pid, PageTable& page_table) {

            std::cout << std::dec << "Killing pid: " << pid << "\n";

            for (auto& vec : priority_map) {
                auto it = std::find_if(vec.begin(), vec.end(), [pid](const PCB& p) {
                    return p.cpu.get_pid() == pid;
                });

                if (it != vec.end()) {
                    for (auto addr : it->mmu.pages_used()) {
                        page_table.free(addr);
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
        
        std::optional<uint32_t> add_to_priority_map(MemoryManager&& mmu, uint8_t priority) {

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

            if (!lowest_pid) return {};

            std::cout << std::dec << "Added pid: " << *lowest_pid << "\n";

            pids_in_use.insert(*lowest_pid);
            priority_map[priority].push_back(PCB(*lowest_pid, std::move(mmu)));
            return *lowest_pid;
        }

    };

    std::vector<uint8_t> memory;
    PageTable pages;
    Processes processes;
    uint8_t current_step_priority = 31;
    std::size_t current_step_process = 0;
    std::stack<std::function<void()>> priority_postpone_func;

public:

    MidOS(uint32_t mem_size = 65536)
        : memory(mem_size, 0)
        , pages(mem_size / 256) {}

    std::size_t get_process_count() const { return processes.pids_in_use.size(); }

    std::optional<MemoryManager> allocate_pages(
        std::vector<std::array<uint8_t, 9>>& instructions, 
        std::vector<uint32_t>& page_addrs
    ) {
        uint32_t code_size = instructions.size() * 9;
        uint32_t code_pages = (code_size + 255) / 256;
        uint32_t global_pages = 32;
        uint32_t stack_pages = 64;
        uint32_t heap_pages = 64;
        uint32_t pages_required = code_pages + global_pages + stack_pages + heap_pages;

        auto free_indices = std::views::iota(0u, (uint32_t)pages.size())
            | std::views::filter([&](uint32_t i) { return pages.is_free(i); })
            | std::views::take(pages_required)
            | std::views::transform([](uint32_t i) { return i * 256; });

        std::ranges::copy(free_indices, std::back_inserter(page_addrs));

        if (page_addrs.size() < pages_required) {
            return std::nullopt;
        }

        uint32_t code_limit = code_pages * 256;
        uint32_t global_limit = global_pages * 256;
        uint32_t stack_limit = stack_pages * 256;
        return MemoryManager(memory, page_addrs, code_limit, global_limit, stack_limit);
    }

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

        std::vector<uint32_t> page_addrs;
        auto mmu = allocate_pages(instructions, page_addrs);

        if (!mmu) {
            std::cerr << "Out of memory (and swap) loading " << file_path << std::endl;
        }
        
        auto pid = processes.add_to_priority_map(std::move(*mmu), 15);
        if (!pid) return false;

        for (auto addr : page_addrs) {
            pages.allocate(addr / 256, *pid);
        }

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

    void print_pages_in_use() {
        std::cout << std::dec << "\n";
        for (std::size_t i = 0; i < pages.size(); i++) {
            auto owner = pages.owner[i];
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
        std::cout << std::dec << "Processing PID: " << pid << " <";

        auto quantum = current_step_priority + 1;
        auto ticks_begin = process.cpu.get_ticks();
        auto execution = process.cpu.execute(process.mmu, quantum, input);
        auto total_ticks = process.cpu.get_ticks() - ticks_begin;
        processes.incr_sleeping_processes(total_ticks);
        current_step_process++;

        std::cout << ">\n";

        if (!execution) {
            std::cout << std::dec << "PID " << pid << " failed: " << execution.error() << "\n";
            priority_postpone_func.push([this, pid](){ processes.kill_process(pid, pages); });
            return true;
        }

        auto result = execution->result;

        switch (result) {
            case CPU::ContextSwitch::ProcessTerminated: {
                priority_postpone_func.push([this, pid](){ processes.kill_process(pid, pages); });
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
