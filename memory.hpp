#pragma once

#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <optional>
#include <stdexcept>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

// Wrapper for generic memory; creates an in_memory vec for the real memory
// and simulates virtual memory by creating swap memory, which can only be
// accessed by swapping it with something that's in in_memory
struct Memory {
    std::vector<uint8_t> in_memory{};
    std::vector<uint8_t> swap{};

    Memory(std::size_t size) : in_memory(size, 0), swap(size * 2, 0) {}

    std::size_t size() {
        return in_memory.size() + swap.size();
    }

    std::optional<uint8_t> read_real_byte(std::size_t idx) const {
        if (idx >= in_memory.size()) return std::nullopt;
        return in_memory[idx];
    }

    bool write_real_byte(std::size_t idx, uint8_t v) {
        if (idx >= in_memory.size()) return false;
        in_memory[idx] = v;
        return true;
    }

private:
    // Intended for when both pages are dirty
    void switch_real_and_swap(std::size_t real_idx, std::size_t swap_idx) {
        if (swap_idx < in_memory.size() || swap_idx >= size()) {
            throw std::runtime_error("Swap index out of bounds");
        }

        if (real_idx >= size()) {
            throw std::runtime_error("Real index out of bounds");
        }

        std::swap(in_memory[real_idx], swap[swap_idx - in_memory.size()]);
    }

    // Intended for {Real Clean Page, Real Dirty Page}
    void load_real_from_swap(std::size_t real_idx, std::size_t swap_idx) {
        if (swap_idx < in_memory.size() || swap_idx >= size()) {
            throw std::runtime_error("Swap index out of bounds");
        }

        if (real_idx >= size()) {
            throw std::runtime_error("Real index out of bounds");
        }

        in_memory[real_idx] = swap[swap_idx - in_memory.size()];
    }

    // Intended for {Real Dirty Page, Swap Clean Page}
    void load_swap_from_real(std::size_t real_idx, std::size_t swap_idx) {
        if (swap_idx < in_memory.size() || swap_idx >= size()) {
            throw std::runtime_error("Swap index out of bounds");
        }

        if (real_idx >= size()) {
            throw std::runtime_error("Real index out of bounds");
        }

        swap[swap_idx - in_memory.size()] = in_memory[real_idx];
    }
public:

    // Intended for when both pages are dirty
    void switch_real_and_swap_pages(std::size_t real_idx, std::size_t swap_idx, uint32_t page_size) {
        for (uint32_t i = 0; i < page_size; i++) {
            switch_real_and_swap(real_idx + i, swap_idx + i);
        }
    }

    // Intended for {Real Clean Page, Real Dirty Page}
    void load_real_from_swap_pages(std::size_t real_idx, std::size_t swap_idx, uint32_t page_size) {
        for (uint32_t i = 0; i < page_size; i++) {
            load_real_from_swap(real_idx + i, swap_idx + i);
        }
    }

    // Intended for {Real Dirty Page, Swap Clean Page}
    void load_swap_from_real_pages(std::size_t real_idx, std::size_t swap_idx, uint32_t page_size) {
        for (uint32_t i = 0; i < page_size; i++) {
            load_swap_from_real(real_idx + i, swap_idx + i);
        }
    }
};


