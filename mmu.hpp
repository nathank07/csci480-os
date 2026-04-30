#pragma once
#include "memory.hpp"
#include <cassert>
#include <cstdint>
#include <expected>
#include <cstring>
#include <functional>
#include <ostream>
#include <span>
#include <vector>

class MemoryManager {

    std::reference_wrapper<Memory> memory;
public:
    mutable std::vector<uint32_t> page_table;
private:
    uint8_t  page_bits;
    uint32_t page_mask;
    uint32_t _global_begin;
    uint32_t _heap_begin;
    uint32_t _stack_begin;
    uint32_t _stack_end;
    uint32_t code_ptr = 0;
    std::function<uint32_t(uint32_t)> replace_virtual_page;
    std::function<void(uint32_t)> on_read;
    std::function<void(uint32_t)> on_write;
    std::uint64_t page_faults = 0;

public:

    MemoryManager(Memory& memory, const std::vector<uint32_t>& pages,
              std::function<uint32_t(uint32_t)> replace_virt_page,
              std::function<void(uint32_t)> on_read_f,
              std::function<void(uint32_t)> on_write_f,
              uint8_t page_bits,
              uint32_t code_pages, uint32_t global_pages,
              uint32_t heap_pages, uint32_t stack_pages)
    : memory(memory)
    , page_table(pages)
    , page_bits(page_bits)
    , page_mask((1u << page_bits) - 1)
    , _global_begin(code_pages << page_bits)
    , _heap_begin(_global_begin + (global_pages << page_bits))
    , _stack_begin(_heap_begin + (heap_pages << page_bits))
    , _stack_end(_stack_begin + (stack_pages << page_bits))
    , replace_virtual_page(replace_virt_page)
    , on_read(on_read_f)
    , on_write(on_write_f)
    {
        assert(_stack_end == size());
    }

    enum class Error {
        OutOfBounds,
        NoInstructionFound,
        OutOfMemory,
        // MMU is not responsible for creating these, but CPU instruction error
        // types are coupled with the MMU error type. The easiest solution is
        // to just allow it to be over here
        StackOverflow,
        StackUnderflow
    };

    friend std::ostream& operator<<(std::ostream& os, Error e) {
        switch (e) {
            case Error::OutOfBounds:        return os << "OutOfBounds";
            case Error::NoInstructionFound: return os << "NoInstructionFound";
            case Error::OutOfMemory:        return os << "OutOfMemory";
            case Error::StackOverflow:      return os << "StackOverflow";
            case Error::StackUnderflow:     return os << "StackUnderflow";
        }
        return os << "Unknown MemoryManager::Error";
    }

    uint32_t page_size()      const { return 1u << page_bits; }
    uint32_t size()           const { return page_table.size() << page_bits; }

    uint32_t global_begin()   const { return _global_begin; }
    uint32_t global_end()     const { return _heap_begin; }

    uint32_t heap_begin()     const { return _heap_begin; }
    uint32_t heap_end()       const { return _stack_begin; }

    uint32_t stack_begin()    const { return _stack_begin; } // low address
    uint32_t stack_end()      const { return _stack_end; }   // high address / initial SP
    
    std::vector<uint32_t> pages_used() {
        std::vector<uint32_t> result = page_table;
        std::transform(result.begin(), result.end(), result.begin(), [this](auto p) { return p >> page_bits; });
        return result;
    }

    std::expected<uint32_t, Error> get_byte_page(uint32_t v_addr) {
        if (v_addr >= size()) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> page_bits;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        return page_table[page];
    }

    std::expected<const uint8_t, Error> read_raw_byte(uint32_t v_addr) const {
        if (v_addr >= size()) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> page_bits;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = v_addr & page_mask;

        auto v = memory.get().read_real_byte(page_table[page] + offset);

        if (!v) {
            page_table[page] = replace_virtual_page(page_table[page]);
            v = memory.get().read_real_byte(page_table[page] + offset);
            if (!v) return std::unexpected(Error::OutOfMemory);
        }

        on_read(page_table[page] >> page_bits);

        return *v;
    }

    std::expected<void, Error> write_raw_byte(uint32_t v_addr, const uint8_t byte) {
        if (v_addr >= size()) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> page_bits;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = v_addr & page_mask;

        if (!memory.get().write_real_byte(page_table[page] + offset, byte)) {
            page_table[page] = replace_virtual_page(page_table[page]);
            if (!memory.get().write_real_byte(page_table[page] + offset, byte))
                return std::unexpected(Error::OutOfMemory);
        }

        on_write(page_table[page] >> page_bits);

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
        return write_raw(code_ptr, std::span<const uint8_t>(bytes.data(), 9))
            .transform([&]() { code_ptr += 9; });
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
        return write_raw(v_addr,
            std::span<const uint8_t>
            (reinterpret_cast<const uint8_t*>(&v), 4));
    }

    std::expected<uint32_t, Error> pop_stack(uint32_t v_addr) {
        return read_raw(v_addr, 4)
            .transform([](auto&& bytes){
                uint32_t v;
                std::memcpy(&v, bytes.data(), 4);
                return v;
            });
    }

};
