#pragma once
#include <cstdint>
#include <expected>
#include <cstring>
#include <iomanip>
#include <ostream>
#include <span>
#include <vector>
#include <ranges>
#include <functional>

class MemoryManager {

    struct MemoryArea {
        uint32_t ptr;
        uint32_t limit;
    };

    std::reference_wrapper<std::vector<uint8_t>> memory;
    uint16_t page_size = 256;
    std::vector<uint32_t> pages;
    uint32_t size;

    MemoryArea code;
    MemoryArea global;
    MemoryArea heap;
    MemoryArea stack;

public:

    MemoryManager(std::vector<uint8_t>& memory, const std::vector<uint32_t>& pages, uint32_t code_limit = 4096, uint32_t global_limit = 4096, uint32_t stack_limit = 8192)
        : memory(memory)
        , pages(pages)
        , size(this->pages.size() * page_size)
        , code{ 0, code_limit }
        , global{ code_limit, code_limit + global_limit }
        , heap{ code_limit + global_limit, size - stack_limit }
        , stack{ size, size - stack_limit }
    {
        
    }

    enum class Error {
        OutOfBounds,
        NoInstructionFound,
        StackOverflow,
        StackUnderflow
    };

    friend std::ostream& operator<<(std::ostream& os, Error e) {
        switch (e) {
            case Error::OutOfBounds:        return os << "OutOfBounds";
            case Error::NoInstructionFound:  return os << "NoInstructionFound";
            case Error::StackOverflow:       return os << "StackOverflow";
            case Error::StackUnderflow:      return os << "StackUnderflow";
        }
        return os << "Unknown MemoryManager::Error";
    }

    std::vector<uint32_t> pages_used() {
        std::vector<uint32_t> result = pages;
        std::transform(result.begin(), result.end(), result.begin(), [&](auto& p) { return p / page_size; });
        return result;
    }

    std::expected<const uint8_t, Error> read_raw_byte(uint32_t addr) const {
        if (addr >= size) return std::unexpected(Error::OutOfBounds);
        uint32_t page = addr >> 8;
        if (page >= pages.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = addr & 0xFF;
        return memory.get()[pages[page] + offset];
    }

    std::expected<void, Error> write_raw_byte(uint32_t addr, const uint8_t byte) {
        if (addr >= size) return std::unexpected(Error::OutOfBounds);
        uint32_t page = addr >> 8;
        if (page >= pages.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = addr & 0xFF;
        memory.get()[pages[page] + offset] = byte;
        return {};
    }

    std::expected<std::vector<uint8_t>, Error> read_raw(uint32_t addr, uint32_t size_bytes) const {
        std::vector<uint8_t> v;
        v.reserve(size_bytes);

        for (uint32_t i = 0; i < size_bytes; i++) {
            auto byte = read_raw_byte(addr + i);
            if (!byte) return std::unexpected(byte.error());
            v.push_back(*byte);
        }

        return v;
    }

    std::expected<void, Error> write_raw(uint32_t addr, std::span<const uint8_t> chunk) {
        for (uint32_t i = 0; i < chunk.size(); i++) {
            auto ok = write_raw_byte(addr + i, chunk[i]);
            if (!ok) return ok;
        }

        return {};
    }

    std::expected<void, Error> write_instr(const std::array<uint8_t, 9>& bytes) {
        if (code.ptr + 9 > code.limit)
            return std::unexpected(Error::OutOfBounds);

        return write_raw(code.ptr, std::span<const uint8_t>(bytes.data(), 9))
            .transform([&]() { code.ptr += 9; });
    }

    std::expected<std::array<uint8_t, 9>, Error> read_instr(uint32_t addr) {
        std::array<uint8_t, 9> bytes;
        for (uint32_t i = 0; i < 9; i++) {
            auto byte = read_raw_byte(addr + i);
            if (!byte) return std::unexpected(byte.error());
            bytes[i] = *byte;
        }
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

};
