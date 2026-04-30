#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

// Simple heap allocator that tries to find the first contiguous run of pages
// and returns it's allocation. Does not have any notion of page size or 
// memory size of the things you are allocating because it simply doesn't
// need it. This would need to be extended to support page sizes if you 
// were to want to pack heap objects
class HeapAllocator {
public:
    struct Allocation {
        uint32_t begin_page;
        uint32_t page_count;
    };

private:
    std::vector<bool> pages_used;
    std::unordered_map<uint32_t, Allocation> allocations;

public:
    HeapAllocator(uint32_t heap_page_count)
        : pages_used(heap_page_count, false)
    {}

    uint32_t page_count() const {
        return static_cast<uint32_t>(pages_used.size());
    }

    std::optional<Allocation> alloc(uint32_t pages_needed) {
        if (pages_needed == 0) return std::nullopt;

        if (pages_needed > page_count()) {
            return std::nullopt;
        }

        uint32_t run_start = 0;
        uint32_t run_len = 0;

        // Find contiguous block of pages
        for (uint32_t i = 0; i < page_count(); i++) {
            if (!pages_used[i]) {
                if (run_len == 0) run_start = i;
                run_len++;

                if (run_len == pages_needed) {
                    for (uint32_t j = 0; j < pages_needed; j++) {
                        pages_used[run_start + j] = true;
                    }

                    Allocation allocation{run_start, pages_needed};
                    allocations[run_start] = allocation;

                    return allocation;
                }
            } else {
                run_len = 0;
            }
        }

        return std::nullopt;
    }

    std::optional<Allocation> free(uint32_t begin_page) {
        auto it = allocations.find(begin_page);
        if (it == allocations.end()) {
            return std::nullopt;
        }

        const auto allocation = it->second;

        for (uint32_t i = 0; i < allocation.page_count; i++) {
            pages_used[allocation.begin_page + i] = false;
        }

        allocations.erase(it);
        return allocation;
    }

};