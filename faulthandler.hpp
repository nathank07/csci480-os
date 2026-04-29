#pragma once

#include "memory.hpp"
#include "processmanager.hpp"
#include "pager.hpp"
#include <cstdint>
#include <iostream>

struct FaultHandler {

private:

    struct SwappedPages {
        Page& in_real;
        Page& in_swap;
    };

    // Swaps pages optimally for you depending on if pages are dirty.
    // Also swaps the metadata of the pages themselves, so that they
    // are tracked and printed properly as the correct PID
    static SwappedPages swap_pages(Memory& memory, Pager& pager, uint32_t real_addr, uint32_t swap_addr) {
        Page& real_page = *pager.pages_in_use[real_addr / MemoryManager::page_size];
        Page& swap_page = *pager.pages_in_use[swap_addr / MemoryManager::page_size];
        if (real_page.is_dirty && swap_page.is_dirty) {
            memory.switch_real_and_swap_pages(real_addr, swap_addr, MemoryManager::page_size);
        } else if (real_page.is_dirty) {
            memory.load_swap_from_real_pages(real_addr, swap_addr, MemoryManager::page_size);
        } else if (swap_page.is_dirty) {
            memory.load_real_from_swap_pages(real_addr, swap_addr, MemoryManager::page_size);
        }
        std::swap(real_page, swap_page);
        return { real_page, swap_page };
    }

    static auto get_addr(uint32_t idx) {
        return idx * MemoryManager::page_size;
    }

    // Many implementations have the same reader and writer, with the only
    // difference being that the writer marks pages as dirty, so this helper
    // function is created to simply reuse the reader function.
    static auto dirtier(Pager& pager, auto reader) {
        return [&pager, reader](uint32_t page_idx) {
            reader(page_idx);
            if (pager.pages_in_use[page_idx]) {
                pager.pages_in_use[page_idx]->is_dirty = true;
            }
        };
    }

public:

    // Decorator function for page fault handlers to count page faults
    static auto counter(auto handler, uint64_t& page_fault_counter) {
        return [handler, &page_fault_counter](uint32_t swap_addr){
            page_fault_counter++;
            return handler(swap_addr);
        };
    }

    struct Clock {

        // Reference pages on memory access
        static auto reader(Pager& pager) {
            return [&pager](uint32_t page_idx) {
                if (pager.pages_in_use[page_idx])
                    pager.pages_in_use[page_idx]->is_referenced = true;
            };
        }

        static auto writer(Pager& pager) {
            return dirtier(pager, reader(pager));
        }

        // Iterates through the vector until it finds something that isn't
        // referenced, marking pages as not referenced as it iterates through
        // Since the page is swapped in place; and the clock algorithm does not
        // reorder lists, it does not touch the order of the vector
        static auto handler(Memory& memory, ProcessManager& processes, Pager& pager) {
            return [&memory, &processes, &pager](uint32_t swap_addr) -> uint32_t {
                // Find the first page that is not referenced as previously mentioned
                while (true) {
                    Frame& frame = pager.real_frames[pager.clock_hand];
                    Page& page = pager.page_at_idx(frame.page_idx);
                    if (!page.is_referenced) break;
                    page.is_referenced = false;
                    pager.clock_hand = (pager.clock_hand + 1) % pager.real_frames.size();
                }

                uint32_t victim_idx = pager.real_frames[pager.clock_hand].page_idx;
                uint32_t victim_real_addr = get_addr(victim_idx);

                auto [in_real, in_swap] = swap_pages(memory, pager, victim_real_addr, swap_addr);
                processes.change_pid_page_to(in_swap.pid, victim_real_addr, swap_addr);
                // Prevents this specific page from getting immediately evicted (thrashed)
                // when loading multiple files, in the case that there are other
                // invalid references in the list - they'd likely be a better
                // eviction candidate.
                in_real.is_referenced = true;

                std::cout << "\033[31m"
                        << "PF:" << in_swap.pid << "->" << in_real.pid
                        << "\033[0m\n";

                pager.clock_hand = (pager.clock_hand + 1) % pager.real_frames.size();

                return victim_real_addr;
            };
        }

    };

    struct Fifo {

        // FIFO does not do anything with pages, so just do nothing
        static auto reader(Pager&) {
            return [](uint32_t){};
        }

        static auto writer(Pager& pager) {
            return dirtier(pager, reader(pager));
        }

        // Uses the vector in pager as a queue by handling it in FIFO order;
        // Removes the front, swaps it, and and pushes the newly swapped
        // page into the end of the vector
        static auto handler(Memory& memory, ProcessManager& processes, Pager& pager) {
            return [&memory, &processes, &pager](uint32_t swap_addr) -> uint32_t {
                Frame victim_frame = pager.real_frames.front();
                pager.real_frames.erase(pager.real_frames.begin());

                uint32_t victim_idx = victim_frame.page_idx;
                uint32_t victim_real_addr = get_addr(victim_idx);

                auto [in_real, in_swap] = swap_pages(memory, pager, victim_real_addr, swap_addr);
                processes.change_pid_page_to(in_swap.pid, victim_real_addr, swap_addr);

                std::cout << "\033[31m"
                        << "PF:" << in_swap.pid << "->" << in_real.pid
                        << "\033[0m\n";

                pager.real_frames.push_back(victim_frame);

                return victim_real_addr;
            };
        }

    };

    
};