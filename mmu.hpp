#pragma once
#include "memory.hpp"
#include <cstdint>
#include <expected>
#include <cstring>
#include <functional>
#include <ostream>
#include <span>
#include <vector>

class MemoryManager {

    struct MemoryArea {
        uint32_t ptr;
        uint32_t limit;
    };

    std::reference_wrapper<Memory> memory;
public:
    mutable std::vector<uint32_t> page_table;
private:
    uint32_t size;
    std::function<uint32_t(uint32_t)> replace_virtual_page;
    std::function<void(uint32_t)> on_read;
    std::function<void(uint32_t)> on_write;
    std::uint64_t page_faults = 0;

    MemoryArea code;
    MemoryArea global;
    MemoryArea heap;
    MemoryArea stack;

public:

    static constexpr uint16_t page_size = 256;

    MemoryManager(Memory& memory, const std::vector<uint32_t>& pages, std::function<uint32_t(uint32_t)> replace_virt_page, 
                  std::function<void(uint32_t)> on_read_f, std::function<void(uint32_t)> on_write_f, 
                  uint32_t code_limit = 4096, uint32_t global_limit = 4096, uint32_t stack_limit = 8192)
        : memory(memory)
        , page_table(pages)
        , size(this->page_table.size() * page_size)
        , replace_virtual_page(replace_virt_page)
        , on_read(on_read_f)
        , on_write(on_write_f)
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
        StackUnderflow,
        OutOfMemory
    };

    friend std::ostream& operator<<(std::ostream& os, Error e) {
        switch (e) {
            case Error::OutOfBounds:         return os << "OutOfBounds";
            case Error::NoInstructionFound:  return os << "NoInstructionFound";
            case Error::StackOverflow:       return os << "StackOverflow";
            case Error::StackUnderflow:      return os << "StackUnderflow";
            case Error::OutOfMemory:         return os << "OutOfMemory";
        }
        return os << "Unknown MemoryManager::Error";
    }

    std::vector<uint32_t> pages_used() {
        std::vector<uint32_t> result = page_table;
        std::transform(result.begin(), result.end(), result.begin(), [](auto p) { return p >> 8; });
        return result;
    }

    std::expected<uint32_t, Error> get_byte_page(uint32_t v_addr) {
        if (v_addr >= size) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> 8;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        return page_table[page];
    }

    std::expected<const uint8_t, Error> read_raw_byte(uint32_t v_addr) const {
        if (v_addr >= size) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> 8;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = v_addr & 0xFF;

        auto v = memory.get().read_real_byte(page_table[page] + offset);

        if (!v) {
            page_table[page] = replace_virtual_page(page_table[page]);
            v = memory.get().read_real_byte(page_table[page] + offset);
            if (!v) return std::unexpected(Error::OutOfMemory);
        }

        on_read(page_table[page] / page_size);

        return *v;
    }

    std::expected<void, Error> write_raw_byte(uint32_t v_addr, const uint8_t byte) {
        if (v_addr >= size) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> 8;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = v_addr & 0xFF;

        if (!memory.get().write_real_byte(page_table[page] + offset, byte)) {
            page_table[page] = replace_virtual_page(page_table[page]);
            if (!memory.get().write_real_byte(page_table[page] + offset, byte))
                return std::unexpected(Error::OutOfMemory);
        }
        
        on_write(page_table[page] / page_size);

        return {};
    }

    std::expected<std::vector<uint8_t>, Error> read_raw(uint32_t v_addr, uint32_t size_bytes) const {
        std::vector<uint8_t> v;
        v.reserve(size_bytes);

        for (uint32_t i = 0; i < size_bytes; i++) {
            auto byte = read_raw_byte(v_addr + i);
            if (!byte) return std::unexpected(byte.error());
            v.push_back(*byte);
        }

        return v;
    }

    std::expected<void, Error> write_raw(uint32_t v_addr, std::span<const uint8_t> chunk) {
        for (uint32_t i = 0; i < chunk.size(); i++) {
            auto ok = write_raw_byte(v_addr + i, chunk[i]);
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

    std::expected<std::array<uint8_t, 9>, Error> read_instr(uint32_t v_addr) {
        std::array<uint8_t, 9> bytes;
        for (uint32_t i = 0; i < 9; i++) {
            auto byte = read_raw_byte(v_addr + i);
            if (!byte) return std::unexpected(byte.error());
            bytes[i] = *byte;
        }
        return bytes;
    }

    std::expected<void, Error> push_stack(uint32_t v_addr, uint32_t v) {
        if (v_addr < stack.limit || v_addr + 4 > size)
            return std::unexpected(Error::StackOverflow);

        return write_raw(v_addr,
            std::span<const uint8_t>
            (reinterpret_cast<const uint8_t*>(&v), 4));
    }

    std::expected<uint32_t, Error> pop_stack(uint32_t v_addr) {
        if (v_addr >= size)
            return std::unexpected(Error::StackUnderflow);

        return read_raw(v_addr, 4)
            .transform([](auto&& bytes){
                uint32_t v;
                std::memcpy(&v, bytes.data(), 4);
                return v;
            });
    }

    uint32_t sp_pos() {
        return size;
    }

};
