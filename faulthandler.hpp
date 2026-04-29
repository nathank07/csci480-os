#pragma once

#include "memory.hpp"
#include "processmanager.hpp"
#include "pager.hpp"
#include <cstdint>
#include <iostream>

struct FaultHandler {

private:
    // Swaps pages optimally for you depending on if pages are dirty
    static void swap_physically(Memory& memory, Pager& pager, uint32_t real_addr, uint32_t swap_addr) {
        const Page& real_page = *pager.pages_in_use[real_addr / MemoryManager::page_size];
        const Page& swap_page = *pager.pages_in_use[swap_addr / MemoryManager::page_size];
        if (real_page.is_dirty && swap_page.is_dirty) {
            memory.switch_real_and_swap_pages(real_addr, swap_addr, MemoryManager::page_size);
        } else if (real_page.is_dirty) {
            memory.load_swap_from_real_pages(real_addr, swap_addr, MemoryManager::page_size);
        } else if (swap_page.is_dirty) {
            memory.load_real_from_swap_pages(real_addr, swap_addr, MemoryManager::page_size);
        }
    }

    static auto dirtier(Pager& pager, auto reader) {
        return [&pager, reader](uint32_t page_idx) {
            reader(page_idx);
            if (pager.pages_in_use[page_idx]) {
                pager.pages_in_use[page_idx]->is_dirty = true;
            }
        };
    }

public:

    static auto counter(auto handler, uint64_t& page_fault_counter) {
        return [handler, &page_fault_counter](uint32_t swap_addr){
            page_fault_counter++;
            return handler(swap_addr);
        };
    }

    struct Clock {

        static auto reader(Pager& pager) {
            return [&pager](uint32_t page_idx) {
                if (pager.pages_in_use[page_idx])
                    pager.pages_in_use[page_idx]->is_referenced = true;
            };
        }

        static auto writer(Pager& pager) {
            return dirtier(pager, reader(pager));
        }

        static auto handler(Memory& memory, ProcessManager& processes, Pager& pager) {
            return [&memory, &processes, &pager](uint32_t swap_addr) -> uint32_t {
                while (true) {
                    Frame& frame = pager.real_frames[pager.clock_hand];
                    Page& page = *pager.pages_in_use[frame.page_idx];
                    if (!page.is_referenced) break;
                    page.is_referenced = false;
                    pager.clock_hand = (pager.clock_hand + 1) % pager.real_frames.size();
                }

                Frame victim_frame = pager.real_frames[pager.clock_hand];
                uint32_t victim_idx = victim_frame.page_idx;
                uint32_t victim_real_addr = victim_idx * MemoryManager::page_size;

                Page victim_page = *pager.pages_in_use[victim_idx];
                uint32_t victim_pid = victim_page.pid;

                uint32_t swap_idx = swap_addr / MemoryManager::page_size;
                Page incoming_page = *pager.pages_in_use[swap_idx];
                incoming_page.is_referenced = false;

                swap_physically(memory, pager, victim_real_addr, swap_addr);

                processes.change_pid_page_to(victim_pid, victim_real_addr, swap_addr);

                pager.pages_in_use[swap_idx] = victim_page;
                pager.pages_in_use[victim_idx] = incoming_page;

                std::cout << "\033[31m"
                        << "PF:" << victim_page.pid << "->" << incoming_page.pid
                        << "\033[0m\n";

                pager.clock_hand = (pager.clock_hand + 1) % pager.real_frames.size();

                return victim_real_addr;
            };
        }

    };

    struct Fifo {

        static auto reader(Pager&) {
            return [](uint32_t){};
        }

        static auto writer(Pager& pager) {
            return dirtier(pager, reader(pager));
        }

        static auto handler(Memory& memory, ProcessManager& processes, Pager& pager) {
            return [&memory, &processes, &pager](uint32_t swap_addr) -> uint32_t {
                Frame victim_frame = pager.real_frames.front();
                pager.real_frames.erase(pager.real_frames.begin());

                uint32_t victim_idx = victim_frame.page_idx;
                uint32_t victim_real_addr = victim_idx * MemoryManager::page_size;

                Page victim_page = *pager.pages_in_use[victim_idx];
                uint32_t victim_pid = victim_page.pid;

                uint32_t swap_idx = swap_addr / MemoryManager::page_size;
                Page incoming_page = *pager.pages_in_use[swap_idx];

                swap_physically(memory, pager, victim_real_addr, swap_addr);

                processes.change_pid_page_to(
                    victim_pid,
                    victim_real_addr,
                    swap_addr
                );

                pager.pages_in_use[swap_idx] = victim_page;
                pager.pages_in_use[victim_idx] = incoming_page;

                std::cout << "\033[31m"
                        << "PF:" << victim_page.pid << "->" << incoming_page.pid
                        << "\033[0m\n";

                pager.real_frames.push_back(victim_frame);

                return victim_real_addr;
            };
        }

    };

    
};