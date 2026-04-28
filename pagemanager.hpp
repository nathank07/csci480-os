#pragma once

#include "memory.hpp"
#include "mmu.hpp"
#include <algorithm>
#include <cstdint>
#include <optional>
#include <queue>
#include <ranges>
#include <vector>

struct Page {
    uint32_t pid;
    // is_valid not needed because it's handled by the memory class
    bool is_dirty = false;
};

struct PageManager {
    std::vector<std::optional<Page>> pages_in_use;
    std::queue<uint32_t> real_pages_queue;

    PageManager(std::size_t num_pages)
        : pages_in_use(num_pages + (num_pages * 2), std::nullopt) {}

    std::size_t size() const { return pages_in_use.size(); }

    bool is_free(std::size_t i) const { 
        return pages_in_use[i] == std::nullopt; 
    }

    void allocate(std::size_t i, uint32_t pid, Memory&) {
        pages_in_use[i] = Page{pid};
        if (i < size() / 3)
            real_pages_queue.push(i);
    }

    void free(std::size_t i) {
        pages_in_use[i] = std::nullopt;
    }

    uint32_t next_free_page_idx() {
        if (real_pages_queue.empty()) return 0;
        uint32_t idx = real_pages_queue.front();
        real_pages_queue.pop();
        return idx;
    }

    std::optional<MemoryManager> create_memory_manager(
        std::vector<std::array<uint8_t, 9>>& instructions,
        std::vector<uint32_t>& maybe_page_addrs,
        Memory& memory,
        std::function<uint32_t(uint32_t)> replace_virtual_page
    ) 
    {
        uint32_t code_size = instructions.size() * 9;
        uint32_t code_pages = (code_size + 255) / 256;
        uint32_t global_pages = 0; // these two not used because it's hard to
        uint32_t heap_pages = 0;  // demonstrate swap usage, and the compiler/os doesnt support
                                 // these two memory spaces 
        uint32_t stack_pages = 2;
        uint32_t pages_required = code_pages + global_pages + stack_pages + heap_pages;

        auto free_indices = std::views::iota(0u, (uint32_t)size())
            | std::views::filter([&](uint32_t i) { return is_free(i); })
            | std::views::take(pages_required)
            | std::views::transform([](uint32_t i) { return i * 256; });

        std::ranges::copy(free_indices, std::back_inserter(maybe_page_addrs));

        if (maybe_page_addrs.size() < pages_required) {
            return std::nullopt;
        }

        uint32_t code_limit = code_pages * 256;
        uint32_t global_limit = global_pages * 256;
        uint32_t stack_limit = stack_pages * 256;

        return MemoryManager(
            memory, maybe_page_addrs, 
            replace_virtual_page, 
            code_limit, global_limit, stack_limit
        );
    }
};