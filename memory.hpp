#pragma once
#include <cstdint>
#include <expected>
#include <cstring>
#include <iomanip>
#include <ostream>
#include <span>
#include <vector>
#include <unordered_set>

class MemoryManager {

    struct MemoryArea {
        std::size_t ptr;
        std::size_t limit;
    };

    std::size_t size;
    std::vector<uint8_t> memory;

    MemoryArea code;
    MemoryArea global;
    MemoryArea heap;
    MemoryArea stack;

public:

    MemoryManager(std::size_t size = 65536, std::size_t code_limit = 4096, std::size_t global_limit = 4096, std::size_t stack_limit = 8192)
        : size(size)
        , memory(size, 0)
        , code{ 0, code_limit }
        , global{ code_limit, code_limit + global_limit }
        , heap{ code_limit + global_limit, size - stack_limit }
        , stack{ size, size - stack_limit }
    {}

    enum class Error {
        OutOfBounds,
        NoInstructionFound,
        StackOverflow,
        StackUnderflow
    };


    std::expected<std::span<const uint8_t>, Error> read_raw(std::size_t addr, std::size_t size_bytes) const {
        if (addr + size_bytes > size || addr + size_bytes < addr)
            return std::unexpected(Error::OutOfBounds);

        return std::span<const uint8_t>(memory.data() + addr, size_bytes);
    }

    std::expected<void, Error> write_raw(std::size_t addr, std::span<const uint8_t> chunk) {
        if (addr + chunk.size() > size || addr + chunk.size() < addr)
            return std::unexpected(Error::OutOfBounds);

        std::memcpy(memory.data() + addr, chunk.data(), chunk.size());
        return {};
    }

    std::expected<void, Error> write_instr(const std::array<uint8_t, 9>& bytes) {
        if (code.ptr + 9 > code.limit)
            return std::unexpected(Error::OutOfBounds);

        return write_raw(code.ptr, std::span<const uint8_t>(bytes.data(), 9))
            .transform([&]() { code.ptr += 9; });
    }

    std::expected<std::array<uint8_t, 9>, Error> read_instr(std::size_t addr) {
        if (addr + 9 > size || addr + 9 < addr)
            return std::unexpected(Error::OutOfBounds);

        std::array<uint8_t, 9> bytes;
        std::memcpy(bytes.data(), memory.data() + addr, 9);
        return bytes;
    }

    std::expected<void, Error> push_stack(uint32_t v) {
        stack.ptr -= 4;

        if (stack.ptr <= heap.ptr || stack.ptr < stack.limit) {
            stack.ptr += 4;
            return std::unexpected(Error::StackOverflow);
        }

        return write_raw(stack.ptr, 
            std::span<const uint8_t>
            (reinterpret_cast<const uint8_t*>(&v), 4));
    }

    std::expected<uint32_t, Error> pop_stack() {
        if (stack.ptr >= size) 
            return std::unexpected(Error::StackUnderflow);
        
        return read_raw(stack.ptr, 4)
            .transform([&](auto&& bytes){
                uint32_t v;
                std::memcpy(&v, bytes.data(), 4);
                stack.ptr += 4;
                return v;
            });
    }

    friend std::ostream& operator<<(std::ostream& os, const MemoryManager& mm) {
        for (std::size_t i = 0; i < 256; ++i) {
            if (i > 0 && i % 9 == 0)
                os << '\n';
            os << std::hex << std::setfill('0') << std::setw(2)
               << static_cast<int>(mm.memory[i]) << ' ';
        }
        return os;
    }
};

