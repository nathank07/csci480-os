#pragma once

#include "pager.hpp"
#include "pcb.hpp"
#include <cassert>
#include <algorithm>
#include <set>

struct ProcessManager {
    std::array<std::vector<PCB>, 32> priority_map;
    std::set<uint32_t> pids_in_use;

    void kill_process(uint32_t pid, Pager& pager) {

        std::cout << std::dec << "Killing PID: " << pid << "\n";

        for (auto& vec : priority_map) {
            auto it = std::find_if(vec.begin(), vec.end(), [pid](const PCB& p) {
                return p.cpu.get_pid() == pid;
            });

            if (it != vec.end()) {
                for (auto addr : it->mmu.pages_used()) {
                    pager.free(addr);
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

        auto lowest_pid = [&]() -> std::optional<uint32_t> {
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

        std::cout << std::dec 
            << "Added priority " << std::to_string(priority) 
            << " PID: " << *lowest_pid << "\n";

        pids_in_use.insert(*lowest_pid);
        priority_map[priority].push_back(PCB(*lowest_pid, std::move(mmu)));
        return *lowest_pid;
    }

    // Finds a PID, and replaces one of it's pages with another page. 
    // This is a helper function meant to be passed to the MMU lambda,
    // so that on a page fault, when a swap is preformed, the old pid
    // doesn't accidentally share a page with the new swap performed.
    void change_pid_page_to(uint32_t outdated_pid, uint32_t replace_page_addr, uint32_t with_page_addr) {
        for (auto& vec : priority_map) {
            auto it = std::find_if(vec.begin(), vec.end(), [outdated_pid](const PCB& p) {
                return p.cpu.get_pid() == outdated_pid;
            });

            if (it != vec.end()) {
                std::ranges::replace(it->mmu.page_table, replace_page_addr, with_page_addr);
                return;
            }
        }
    }
};