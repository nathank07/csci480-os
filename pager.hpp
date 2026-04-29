#pragma once

#include "memory.hpp"
#include "mmu.hpp"
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

enum class PageType { Code, Global, Heap, Stack };

struct Page {
    uint32_t pid;
    PageType type = PageType::Code;
    // is_valid not needed because it's handled by the memory class
    bool is_dirty = false;
    bool is_referenced = false;
};

struct Frame {
    uint32_t page_idx;
};

struct Pager {

    std::vector<std::optional<Page>> pages_in_use;
    std::vector<Frame> real_frames;
    uint32_t clock_hand = 0;

    Pager(std::size_t num_pages)
        : pages_in_use(num_pages + (num_pages * 2), std::nullopt) {}

    std::size_t size() const { return pages_in_use.size(); }

    bool is_free(std::size_t i) const {
        return pages_in_use[i] == std::nullopt;
    }

    Page& page_at_idx(uint32_t idx)   { return *pages_in_use[idx]; }
    Page& page_at_addr(uint32_t addr) { return *pages_in_use[addr / MemoryManager::page_size]; }

    void allocate(std::size_t i, uint32_t pid, Memory&, PageType type = PageType::Code) {
        pages_in_use[i] = Page{pid, type};
        if (i < size() / 3)
            real_frames.push_back(Frame{static_cast<uint32_t>(i)});
    }

    void free(std::size_t i) {
        pages_in_use[i] = std::nullopt;
    }

    std::optional<MemoryManager> create_memory_manager(
        std::vector<std::array<uint8_t, 9>>& instructions,
        std::vector<std::pair<uint32_t, PageType>>& maybe_page_addrs,
        Memory& memory,
        std::function<uint32_t(uint32_t)> replace_virtual_page,
        std::function<void(uint32_t)> on_read,
        std::function<void(uint32_t)> on_write
    )
    {
        uint32_t code_size = instructions.size() * 9;
        uint32_t code_pages = (code_size + 255) / 256;
        uint32_t global_pages = 4; 
        uint32_t heap_pages = 8;  
        uint32_t stack_pages = 2;
        uint32_t pages_required = code_pages + global_pages + stack_pages + heap_pages;

        auto page_type_for = [&](uint32_t j) -> PageType {
            if (j < code_pages)                                    return PageType::Code;
            if (j < code_pages + global_pages)                     return PageType::Global;
            if (j < code_pages + global_pages + heap_pages)        return PageType::Heap;
            return PageType::Stack;
        };

        uint32_t j = 0;
        for (uint32_t i = 0; i < (uint32_t)size() && j < pages_required; i++) {
            if (is_free(i)) {
                maybe_page_addrs.push_back({i * 256, page_type_for(j)});
                j++;
            }
        }

        if (maybe_page_addrs.size() < pages_required) {
            return std::nullopt;
        }

        std::vector<uint32_t> addrs;
        addrs.reserve(maybe_page_addrs.size());
        for (auto& [addr, _] : maybe_page_addrs) addrs.push_back(addr);

        uint32_t code_limit = code_pages * 256;
        uint32_t global_limit = global_pages * 256;
        uint32_t stack_limit = stack_pages * 256;

        return MemoryManager(
            memory, addrs, replace_virtual_page, on_read, on_write,
            code_limit, global_limit, stack_limit
        );
    }
};