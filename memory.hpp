#pragma once
#include <array>
#include <cstdint>
#include <expected>
#include <cstring>
#include <iomanip>
#include <ostream>
#include <span>


template <std::size_t Size, std::size_t CodeLimit, std::size_t GlobalLimit, std::size_t StackLimit>
class MemoryManager {

    struct MemoryArea {
        std::size_t ptr;
        std::size_t limit;
    };

    std::array<uint8_t, Size> memory{};
    MemoryArea code = { 0, CodeLimit };
    MemoryArea global = { CodeLimit, CodeLimit + GlobalLimit };
    MemoryArea heap = { CodeLimit + GlobalLimit, Size - StackLimit };
    MemoryArea stack = { Size, Size - StackLimit };

public:

    enum class Error {
        OutOfBounds,
        NoInstructionFound,
        StackOverflow,
        StackUnderflow
    };


    std::expected<std::span<const uint8_t>, Error> read_raw(std::size_t addr, std::size_t size_bytes) const {
        if (addr + size_bytes > Size || addr + size_bytes < addr)
            return std::unexpected(Error::OutOfBounds);

        return std::span<const uint8_t>(memory.data() + addr, size_bytes);
    }

    std::expected<void, Error> write_raw(std::size_t addr, std::span<const uint8_t> chunk) {
        if (addr + chunk.size() > Size || addr + chunk.size() < addr)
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
        if (addr + 9 > Size || addr + 9 < addr)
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
        if (stack.ptr >= Size) 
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

using DefaultMemory = MemoryManager<65536, 4096, 4096, 8192>;