
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <optional>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

struct Memory {
    std::vector<uint8_t> in_memory{};
    std::vector<uint8_t> swap{};

    Memory(std::size_t size) : in_memory(size), swap(size * 2) {}

    std::size_t size() {
        return in_memory.size() + swap.size();
    }

    std::optional<uint8_t> get_real_memory(std::size_t idx) {
        if (idx > in_memory.size()) return std::nullopt;
        return in_memory[idx];
    }
};


