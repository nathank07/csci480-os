#pragma once
#include "memory.hpp"
#include "heapallocator.hpp"
#include <cassert>
#include <cstdint>
#include <expected>
#include <cstring>
#include <functional>
#include <ostream>
#include <span>
#include <vector>


/*  
    MMU class that instantiates a page_table full of absolute addresses
    In a linear fashion such that programs think they are at 0x0.

    As an example, imagine this is an 8 bit system and you are program 1: 
    You want the address 0b 1111 0001

    Imagine the offset_bits is set to 6. So you can imagine it looks something
    like this -> 11|11 0001
            page ^   ^ offset

    Or in other words:
    page: 0b10 -> decimal 3
    offset: 0b110001 -> decimal 49

    This means that the offset you take would be page idx 3, at offset 49

    So if your pages look like so: [64, 0, 128]

    You can get the page by getting table[2] + 49

    Which gets converted to 128 + 49 -> 177, the absolute address!

    Which also has the side effect, you can get the page_size by calculating
    2^offset_bits.

    This class is also similar to CPU.hpp - it's free to be copied anywhere
    you need to, because state is encapsulated within itself. This prevents
    the need for serialization, as each MMU has a pointer to one block
    of memory.
*/ 
class MemoryManager {
    std::reference_wrapper<Memory> memory;
public:
    mutable std::vector<uint32_t> page_table;
private:
    uint8_t  offset_bits;
    uint32_t offset_mask;
    uint32_t _global_begin;
    uint32_t _heap_begin;
    uint32_t _stack_begin;
    uint32_t _stack_end;
    uint32_t code_ptr = 0;
    HeapAllocator heap_allocator;
    // Much like on_read and on_write
    std::function<void(uint32_t)> on_heap_allocation;
    std::function<void(uint32_t)> on_heap_deallocation;
    // This callback function allows for the MMU to read and write to page faults
    // as if nothing happened. replace_virtual_page expects the address of the 
    // page that faulted, then returns an address of a real page. It is then
    // expected that you use the return value to update your own array.
    std::function<uint32_t(uint32_t)> replace_virtual_page;
    // Useful functions for page optimization techniques; eg. page dirtying.
    // See pager_idxs() 
    std::function<void(uint32_t)> on_read;
    std::function<void(uint32_t)> on_write;

public:

    MemoryManager(Memory& memory, const std::vector<uint32_t>& pages,
              std::function<uint32_t(uint32_t)> replace_virt_page,
              std::function<void(uint32_t)> on_read_f,
              std::function<void(uint32_t)> on_write_f,
              std::function<void(uint32_t)> on_heap_allocation_f,
              std::function<void(uint32_t)> on_heap_deallocation_f,
              uint8_t _offset_bits,
              uint32_t code_pages, uint32_t global_pages,
              uint32_t heap_pages, uint32_t stack_pages)
    : memory(memory)
    , page_table(pages)
    , offset_bits(_offset_bits)
    , offset_mask((1u << _offset_bits) - 1)
    , _global_begin(code_pages << _offset_bits)
    , _heap_begin(_global_begin + (global_pages << _offset_bits))
    , _stack_begin(_heap_begin + (heap_pages << _offset_bits))
    , _stack_end(_stack_begin + (stack_pages << _offset_bits))
    , heap_allocator(heap_pages)
    , on_heap_allocation(on_heap_allocation_f)
    , on_heap_deallocation(on_heap_deallocation_f)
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

    uint32_t page_size()      const { return 1u << offset_bits; }
    uint32_t size()           const { return page_table.size() << offset_bits; }

    uint32_t global_begin()   const { return _global_begin; }
    uint32_t global_end()     const { return _heap_begin; }

    uint32_t heap_begin()     const { return _heap_begin; }
    uint32_t heap_end()       const { return _stack_begin; }

    // low address
    uint32_t stack_begin()    const { return _stack_begin; } 
    // high address / initial SP
    uint32_t stack_end()      const { return _stack_end; }   
    

    // Like get_pager_idx, but gets all pages. Mainly for processmanager.hpp
    std::vector<uint32_t> pager_idxs() {
        std::vector<uint32_t> result = page_table;
        std::transform(result.begin(), result.end(), result.begin(), [this](auto p) { return p / page_size(); });
        return result;
    }

private:

    // Helper function that is useful for any callback functions such as on_write
    // and on_read. Unconverts the absolute page address so that the parent pager
    // can know what absolute address to affect 
    uint32_t get_pager_idx(uint32_t page) const {
        return page_table[page] / page_size();
    }

public:

    // The ONLY way to read bytes. Although there are helper functions, they all
    // funnel this raw reader that only reads one byte.
    std::expected<const uint8_t, Error> read_raw_byte(uint32_t v_addr) const {
        if (v_addr >= size()) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> offset_bits;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = v_addr & offset_mask;

        auto v = memory.get().read_real_byte(page_table[page] + offset);

        if (!v) {
            page_table[page] = replace_virtual_page(page_table[page]);
            v = memory.get().read_real_byte(page_table[page] + offset);
            if (!v) return std::unexpected(Error::OutOfMemory);
        }

        on_read(get_pager_idx(page));

        return *v;
    }

    // The ONLY way to write bytes. Like read_raw_byte. It's important to note
    // that this is a raw translator and it's not concerned with where it is
    // in memory, just that it's within the bounds.
    std::expected<void, Error> write_raw_byte(uint32_t v_addr, const uint8_t byte) {
        if (v_addr >= size()) return std::unexpected(Error::OutOfBounds);
        uint32_t page = v_addr >> offset_bits;
        if (page >= page_table.size()) return std::unexpected(Error::OutOfBounds);
        uint32_t offset = v_addr & offset_mask;

        if (!memory.get().write_real_byte(page_table[page] + offset, byte)) {
            page_table[page] = replace_virtual_page(page_table[page]);
            if (!memory.get().write_real_byte(page_table[page] + offset, byte))
                return std::unexpected(Error::OutOfMemory);
        }

        on_write(get_pager_idx(page));

        return {};
    }

    // Helper for chunking multiple bytes at a time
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

    // Helper for writing multiple bytes at a time
    std::expected<void, Error> write_raw(uint32_t v_addr, std::span<const uint8_t> chunk) {
        for (uint32_t i = 0; i < chunk.size(); i++) {
            auto ok = write_raw_byte(v_addr + i, chunk[i]);
            if (!ok) return ok;
        }

        return {};
    }

    // Although MMU is mainly a raw writer, it's very convenient to be able to track
    // the code pointer, and write instructions via the MMU. If instructions ever
    // change to be more variable, you might want to replace std::array with a 
    // vector, then push the code_ptr depending on the byte size.
    std::expected<void, Error> write_instr(const std::array<uint8_t, 9>& bytes) {
        return write_raw(code_ptr, std::span<const uint8_t>(bytes.data(), 9))
            .transform([&]() { code_ptr += 9; });
    }

    // See write_instr
    std::expected<std::array<uint8_t, 9>, Error> read_instr(uint32_t v_addr) {
        std::array<uint8_t, 9> bytes;
        for (uint32_t i = 0; i < 9; i++) {
            auto byte = read_raw_byte(v_addr + i);
            if (!byte) return std::unexpected(byte.error());
            bytes[i] = *byte;
        }
        return bytes;
    }

    // Important to note that although it's called "push_stack", this is only
    // a convenience function, because the MMU does not actually check for any
    // concept of a "stack". It's imperative that the CPU checks that this
    // is an actual valid stack location!
    std::expected<void, Error> push_stack(uint32_t v_addr, uint32_t v) {
        return write_raw(v_addr,
            std::span<const uint8_t>
            (reinterpret_cast<const uint8_t*>(&v), 4));
    }

    // Like push_stack, this does not actually have anything to do with a stack.
    // It simply returns a uint32_t presumably to be put in a register.
    std::expected<uint32_t, Error> pop_stack(uint32_t v_addr) {
        return read_raw(v_addr, 4)
            .transform([](auto&& bytes){
                uint32_t v;
                std::memcpy(&v, bytes.data(), 4);
                return v;
            });
    }

private:

    // The heap allocator has no reason to know the underlying page structure,
    // so we make helpers so that the MMU can translate what the heap allocator
    // actually has; then call on_heap_*allocation to determine what needs to be
    // done (for example, set the color). This keeps the MMU responsible for translations
    // but also decouples the heap allocator from needing to be contained within the MMU

    // Heap pages are relative to the heap, translate back to be 
    // relative to the current program
    uint32_t heap_page_to_vaddr(uint32_t heap_page) const {
        return _heap_begin + heap_page * page_size();
    }

    // Same as before; but translate where the heap actually
    // is in the program, to a relative heap address
    uint32_t vaddr_to_heap_page(uint32_t v_addr) const {
        return (v_addr - _heap_begin) / page_size();
    }

    // Converts a relative heap page into the page it is in, in the MMU
    uint32_t heap_page_to_vpage(uint32_t heap_page) const {
        return (_heap_begin >> offset_bits) + heap_page;
    }

    // Converts a relative heap page into the page it is in from the parent
    // (see get_pager_idx())
    uint32_t heap_page_to_pager_idx(uint32_t heap_page) const {
        return get_pager_idx(heap_page_to_vpage(heap_page));
    }

public:

    // Allocates something onto the heap, then returns the virtual address
    std::optional<uint32_t> alloc_heap(uint32_t bytes) {
        if (bytes == 0) return std::nullopt;

        uint32_t pages_needed = (bytes + page_size() - 1) / page_size();

        return heap_allocator.alloc(pages_needed)
            .transform([this](auto allocation) {
                for (uint32_t i = 0; i < allocation.page_count; i++) {
                    on_heap_allocation(heap_page_to_pager_idx(allocation.begin_page + i));
                }

                return heap_page_to_vaddr(allocation.begin_page);
            });
    }

    // Removes something from the heap
    void free_heap(uint32_t addr) {
        if (addr < heap_begin() || addr >= heap_end()) return;

        uint32_t heap_page = vaddr_to_heap_page(addr);

        auto allocation = heap_allocator.free(heap_page);
        if (!allocation) return;
        
        for (uint32_t i = 0; i < allocation->page_count; i++) {
            on_heap_deallocation(heap_page_to_pager_idx(allocation->begin_page + i));
        }
    }
};
