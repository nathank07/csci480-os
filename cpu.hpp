#pragma once

#include "instructions.hpp"
#include "mmu.hpp"
#include "utils.hpp"
#include <cassert>
#include <cstdint>
#include <variant>
#include <iostream>
#include <limits>
#include <optional>

// CPU class that contains pure state, and execution functions. This allows
// for the CPU to be passed into a PCB without any need for serialization, 
// similar to the MMU, where it passes a pure helper module, with a 
// std::reference_wrapper/pointer to one memory block
class CPU {
public:

    using Register = Instruction::Register;

    CPU(uint32_t pid, uint32_t stack_begin, uint32_t stack_end)
    : ticks{0}
    , sleep_state{Sleep::Disabled{}}
    , stack_begin{stack_begin}
    , stack_end{stack_end}
    , registers{}
    , ip{0}
    , pid{pid}
    , sp{stack_end}
    , mem_start{0}
    , sign_flag{true}
    , zero_flag{false} {}

    struct Sleep {
        struct Cycles { uint32_t v; };
        struct Indefinite {};
        struct Disabled {};

        using State = std::variant<Cycles, Indefinite, Disabled>;
    };

    std::optional<uint32_t> incr_sleep(uint32_t cycles) {
        std::optional<uint32_t> cycles_left;

        std::visit(overloads {
            [&](Sleep::Disabled&)   { cycles_left = 0; },
            [&](Sleep::Indefinite&) { cycles_left = {}; },
            [&](Sleep::Cycles& v) {
                v.v = saturating_sub(v.v, cycles);
                if (v.v == 0) sleep_state = Sleep::Disabled{};
                cycles_left = v.v;
            }
        }, sleep_state);

        return cycles_left;
    }

    uint32_t get_pid() const {
        return pid.v;
    }

    uint32_t get_ticks() const {
        return ticks.v;
    }

private:

    struct Flag {
        struct Positive {};
        struct Negative {};
        struct Zero {};

        using State = std::variant<Positive, Negative, Zero>;
    };

    void set_flag(Flag::State s) {
        const auto visitor = overloads {
            [&](Flag::Positive&) {
                sign_flag = false;
                zero_flag = false;
            },
            [&](Flag::Negative&) {
                sign_flag = true;
                zero_flag = false;
            },
            [&](Flag::Zero&) {
                sign_flag = false;
                zero_flag = true;
            }
        };

        std::visit(visitor, s);
    }

    Flag::State get_flag() {
        if (zero_flag) return Flag::Zero{};
        if (sign_flag) return Flag::Negative{};
        return Flag::Positive{};
    }
    
    struct InstructionPointer { uint32_t v; };
    struct StackPointer       { uint32_t v; };
    struct ProcessId          { uint32_t v; };
    struct MemoryStart        { uint32_t v; };
    
    // All non sleep instructions. Using this as the reference is necessary
    // in the event that the CPU sleeps mid-quantum - otherwise the kernel 
    // would overreport clock cycles.
    struct Ticks    { uint32_t v; };
    Ticks ticks;
    Sleep::State sleep_state = Sleep::Disabled{};

    uint32_t stack_begin; // low address: bottom limit for downward-growing stack
    uint32_t stack_end;   // high address: empty-stack SP
    
    std::array<uint32_t, 10> registers; // r1-10
    InstructionPointer ip; // r11
    ProcessId pid;         // r12 - made public
    StackPointer sp;       // r13
    MemoryStart mem_start; // r14

    bool sign_flag = false;
    bool zero_flag = false;


    uint32_t& mut_reg(Register r) {
        if (r <= Register::R10) { return registers[r - 1]; }
        if (r == Register::R11) { return ip.v; };
        // if (r == Register::R12) { return pid.v; }; should not be mutable
        if (r == Register::R13) { return sp.v; };
        if (r == Register::R14) { return mem_start.v; };
        
        assert(false && "R12 mutated");

        __builtin_unreachable();
    }

    uint32_t read_reg(Register r) {
        return mut_reg(r);
    }

    std::array<uint8_t, 4> reg_bytes(Register r) {
        std::array<uint8_t, 4> bytes;
        auto v = read_reg(r);
        std::memcpy(bytes.data(), &v, 4);
        return bytes;
    }

    Instruction::AbsoluteAddress get_abs(Instruction::RelativeAddress address) {
        return Instruction::AbsoluteAddress{ip.v + address.v};
    }

    bool is_io(const Instruction::ISumT& sum_type) {
        return std::visit(overloads {
            [&](const Instruction::Input&)        { return true; },
            [&](const Instruction::Inputc&)       { return true; },
            [&](const Instruction::Printr&)       { return true; },
            [&](const Instruction::Printm&)       { return true; },
            [&](const Instruction::Printcm&)      { return true; },
            [&](const Instruction::Printcr&)      { return true; },
            [&](const auto&)                      { return false; },
        }, sum_type);
    }

    bool advance_ip(const Instruction::ISumT& sum_type) {
        return std::visit(overloads {
            [&](const Instruction::Jmp&)          { return false; },
            [&](const Instruction::Jmpi&)         { return false; },
            [&](const Instruction::Jmpa&)         { return false; },
            [&](const Instruction::Jlt&)          { return false; },
            [&](const Instruction::Jlti&)         { return false; },
            [&](const Instruction::Jlta&)         { return false; },
            [&](const Instruction::Jgt&)          { return false; },
            [&](const Instruction::Jgti&)         { return false; },
            [&](const Instruction::Jgta&)         { return false; },
            [&](const Instruction::Je&)           { return false; },
            [&](const Instruction::Jei&)          { return false; },
            [&](const Instruction::Jea&)          { return false; },
            [&](const Instruction::Call&)         { return false; },
            [&](const Instruction::Callm&)        { return false; },
            [&](const Instruction::Ret&)          { return false; },
            [&](const Instruction::Exit&)         { return false; },
            [&](const auto&)                      { return true; },
        }, sum_type);
    }

    using AA = Instruction::AbsoluteAddress;
    using RA = Instruction::RelativeAddress;
    using Imm = Instruction::Immediate;

    // The MMU does not support stack overflow/underflow, so wrap
    // anything that messes with the stack in their respective functions
    template<typename T>
    auto overflow(std::expected<T, MemoryManager::Error> r) const {
        if (sp.v < stack_begin) {
            return std::expected<T, MemoryManager::Error>(
                std::unexpected(MemoryManager::Error::StackOverflow)
            );
        }
        return r;
    }

    template<typename T>
    auto underflow(std::expected<T, MemoryManager::Error> r) const {
        if (sp.v >= stack_end) {
            return std::expected<T, MemoryManager::Error>(
                std::unexpected(MemoryManager::Error::StackUnderflow)
            );
        }
        return r;
    }

    // **the functions marked auto are std::expected<void, MemoryError>. Manually
    // defining the template for each of them is very ugly though. 
    void incr(Register r) {
        if (r < Register::R1 || r > Register::R14)
            std::cerr << "[incr] invalid register " << (int)r << " at ip=" << ip.v << "\n";
        mut_reg(r) += 1;
    }
    void addi(Register r, Imm i) { mut_reg(r) += i.v; }
    void addr(Register r1, Register r2) { mut_reg(r1) += read_reg(r2); }
    auto pushr(Register r, auto& m) {
        sp.v -= 4;
        return overflow(m.push_stack(sp.v, read_reg(r)));
    }
    auto pushi(Imm i, auto& m) {
        sp.v -= 4;
        return overflow(m.push_stack(sp.v, i.v));
    }
    void movi(Register r, Imm i) { mut_reg(r) = i.v; }
    void movr(Register r1, Register r2) { mut_reg(r1) = read_reg(r2); }
    // ** moves r1 <- [r2] 
    auto movmr(Register r1, Register r2, auto& m) {
        return m.read_raw(read_reg(r2), 4)
            .transform([&](auto&& bytes) {
                uint32_t v;
                std::memcpy(&v, bytes.data(), 4);
                mut_reg(r1) = v;
            });
    }
    // ** moves [r1] <- r2
    auto movrm(Register r1, Register r2, auto& m) {
        return m.write_raw(read_reg(r1), reg_bytes(r2));
    }
    auto movmm(Register r1, Register r2, auto& m) {
        return m.read_raw(read_reg(r2), 4)
            .and_then([&](auto&& bytes) {
                return m.write_raw(read_reg(r1), bytes);
            });
    }
    void printr(Register r, std::ostream& o) { o << std::dec << static_cast<int32_t>(read_reg(r)); }
    auto printm(Register r, auto& m, std::ostream& o) {
        return m.read_raw(read_reg(r), 1)
            .transform([&](auto&& bytes) {
                o << std::hex << bytes[0];
            });
    }
    void printcr(Register r, std::ostream& o) { o << static_cast<char>(read_reg(r)); }
    auto printcm(Register r, auto& m, std::ostream& o) {
        return m.read_raw(read_reg(r), 1)
            .transform([&](auto&& val) {
                o << static_cast<char>(val[0]);
            });
    }
    void jmp(Register r) { jmpa(AA{read_reg(r)}); }
    void jmpi(RA address) { jmpa(get_abs(address)); }
    void jmpa(AA address) { ip.v = address.v; }
    // subs i from r for some reason
    void cmpi(Register r, Imm i) {
        const auto f = [&](int32_t rv, int32_t imm) -> Flag::State {
            if (rv < imm) { return Flag::Negative{}; }
            if (rv > imm) { return Flag::Positive{}; }
            return Flag::Zero{};
        }(static_cast<int32_t>(read_reg(r)), static_cast<int32_t>(i.v));

        set_flag(f);
        mut_reg(r) -= i.v;
    }
    // Like cmpi, subs r2 from r1
    void cmpr(Register r1, Register r2) { cmpi(r1, Imm{ read_reg(r2) }); }

    // Helper functions to deal with the whole jgte jlte je family
    // Examples of usage can be seen in the execute() function
    void jmpif(Register r, Flag::State if_flag) { jmpifa(AA{read_reg(r)}, if_flag); }
    void jmpifi(RA address, Flag::State if_flag) { jmpifa(get_abs(address), if_flag); }
    void jmpifa(AA address, Flag::State if_flag) {
        if (if_flag.index() != get_flag().index()) {
            ip.v += 9;
            return;
        }
        jmpa(address);
    }
    auto call(Register r, auto& m) {
        sp.v -= 4;
        return overflow(m.push_stack(sp.v, ip.v + 9))
            .transform([&]() {
                ip.v += static_cast<int32_t>(read_reg(r));
            });
    }
    auto callm(Register r, auto& m) {
        sp.v -= 4;
        return overflow(m.push_stack(sp.v, ip.v + 9))
            .and_then([&]() {
                return m.read_raw(read_reg(r), 4);
            })
            .transform([&](auto&& bytes) {
                int32_t v;
                std::memcpy(&v, bytes.data(), 4);
                ip.v += v;
            });
    }
    auto ret(auto& m) {
        return underflow(m.pop_stack(sp.v))
            .transform([&](uint32_t ret_addr) {
                sp.v += 4;
                ip.v = ret_addr;
            });
    }

    auto popr(Register r, auto& m) {
        return underflow(m.pop_stack(sp.v))
            .transform([&](uint32_t value) {
                sp.v += 4;
                mut_reg(r) = value;
            });
    }
    auto popm(Register r, auto& m) {
        return underflow(m.pop_stack(sp.v))
            .and_then([&](uint32_t value) {
                sp.v += 4;
                auto bytes = std::array<uint8_t, 4>{};
                std::memcpy(bytes.data(), &value, 4);
                return m.write_raw(read_reg(r),
                    std::span<const uint8_t>(bytes.data(), 4));
            });
    }

    void sleep_(Register r) {
        auto cycles = read_reg(r);
        if (cycles == 0) {
            sleep_state = Sleep::Indefinite{};
        } else {
            sleep_state = Sleep::Cycles{cycles};
        }
    }

    void input(Register r, std::istream& o) {
        int32_t result = 0;
        o >> result;
        o.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        mut_reg(r) = static_cast<uint32_t>(result);
    }

    void inputc(Register r, std::istream& o) {
        char c = 0;
        o.get(c);
        mut_reg(r) = static_cast<uint32_t>(static_cast<uint8_t>(c));
    }

    uint8_t set_priority(Register r) { return read_reg(r); }
    uint8_t set_priority_imm(Imm i) { return i.v; }

    void alloc(Register r1, Register r2, MemoryManager& m) {
        mut_reg(r2) = m.alloc_heap(read_reg(r1)).value_or(0);
    }

    void free_memory(Register r, MemoryManager& m) {
        m.free_heap(read_reg(r));
    }

public:

    using Error = std::variant<Instruction::Error, MemoryManager::Error>;

    enum class ContextSwitch {
        QuantumExpired,
        SleepSwitch,
        IOSwitch,
        ProcessTerminated
    };

    struct CpuExecution { 
        const ContextSwitch result;
        const std::optional<uint8_t> new_priority;
    };

    inline std::expected<CpuExecution, Error> execute(MemoryManager& m, uint32_t quantum, std::istream& input, std::ostream& output) {

        std::optional<uint8_t> new_priority = {};

        for(uint32_t i = 0; i < quantum; i++) {

            // Increment sleep by 0 in the event that it's at Cycles {0}
            // and needs to be waken up. Check if it's Indefinite (!sleep_cycles)
            // or if it's in sleep (*sleep_cycles != 0)
            auto sleep_cycles = incr_sleep(0);
            if (!sleep_cycles || *sleep_cycles != 0) {
                return CpuExecution{ContextSwitch::SleepSwitch, new_priority};
            }

            auto bytes_res = m.read_instr(ip.v);
            if (!bytes_res) return std::unexpected(Error{bytes_res.error()});

            auto instr_res = Instruction::from_bytes(*bytes_res);
            if (!instr_res) return std::unexpected(Error{instr_res.error()});
            auto instr = *instr_res;

            using Res = std::expected<void, MemoryManager::Error>;
            auto result = std::visit(overloads {
                [&](Instruction::Incr& i)    -> Res { incr(i.r); return {}; },
                [&](Instruction::Addi& i)    -> Res { addi(i.r, i.i); return {}; },
                [&](Instruction::Addr& i)    -> Res { addr(i.r1, i.r2); return {}; },
                [&](Instruction::Pushr& i)   -> Res { return pushr(i.r, m); },
                [&](Instruction::Pushi& i)   -> Res { return pushi(i.i, m); },
                [&](Instruction::Movi& i)    -> Res { movi(i.r, i.i); return {}; },
                [&](Instruction::Movr& i)    -> Res { movr(i.r1, i.r2); return {}; },
                [&](Instruction::Movmr& i)   -> Res { return movmr(i.r1, i.r2, m); },
                [&](Instruction::Movrm& i)   -> Res { return movrm(i.r1, i.r2, m); },
                [&](Instruction::Movmm& i)   -> Res { return movmm(i.r1, i.r2, m); },
                [&](Instruction::Printr& i)  -> Res { printr(i.r, output); return {}; },
                [&](Instruction::Printm& i)  -> Res { return printm(i.r, m, output); },
                [&](Instruction::Printcr& i) -> Res { printcr(i.r, output); return {}; },
                [&](Instruction::Printcm& i) -> Res { return printcm(i.r, m, output); },
                [&](Instruction::Cmpi& i)    -> Res { cmpi(i.r, i.i); return {}; },
                [&](Instruction::Cmpr& i)    -> Res { cmpr(i.r1, i.r2); return {}; },
                [&](Instruction::Popr& i)    -> Res { return popr(i.r, m); },
                [&](Instruction::Popm& i)    -> Res { return popm(i.r, m); },
                [&](Instruction::Sleep& i)   -> Res { sleep_(i.r); return {}; },
                [&](Instruction::Input& i)   -> Res { this->input(i.r, input); return {}; },
                [&](Instruction::Inputc& i)  -> Res { inputc(i.r, input); return {}; },
                [&](Instruction::Jmp& i)     -> Res { jmp(i.r); return {}; },
                [&](Instruction::Jmpi& i)    -> Res { jmpi(i.addr); return {}; },
                [&](Instruction::Jmpa& i)    -> Res { jmpa(i.addr); return {}; },
                [&](Instruction::Jlt& i)     -> Res { jmpif(i.r, Flag::Negative{}); return {}; },
                [&](Instruction::Jlti& i)    -> Res { jmpifi(i.addr, Flag::Negative{}); return {}; },
                [&](Instruction::Jlta& i)    -> Res { jmpifa(i.addr, Flag::Negative{}); return {}; },
                [&](Instruction::Jgt& i)     -> Res { jmpif(i.r, Flag::Positive{}); return {}; },
                [&](Instruction::Jgti& i)    -> Res { jmpifi(i.addr, Flag::Positive{}); return {}; },
                [&](Instruction::Jgta& i)    -> Res { jmpifa(i.addr, Flag::Positive{}); return {}; },
                [&](Instruction::Je& i)      -> Res { jmpif(i.r, Flag::Zero{}); return {}; },
                [&](Instruction::Jei& i)     -> Res { jmpifi(i.addr, Flag::Zero{}); return {}; },
                [&](Instruction::Jea& i)     -> Res { jmpifa(i.addr, Flag::Zero{}); return {}; },
                [&](Instruction::Call& i)    -> Res { return call(i.r, m); },
                [&](Instruction::Callm& i)   -> Res { return callm(i.r, m); },
                [&](Instruction::Ret&)       -> Res { return ret(m); },
                [&](Instruction::Exit&)      -> Res { return {}; },
                [&](Instruction::SetPriority& i)  -> Res { new_priority = set_priority(i.r); return {}; },
                [&](Instruction::SetPriorityI& i) -> Res { new_priority = set_priority_imm(i.i); return {}; },
                [&](Instruction::Alloc& i)        -> Res { alloc(i.r1, i.r2, m); return {}; },
                [&](Instruction::FreeMemory& i)   -> Res { free_memory(i.r, m); return {};},
            }, instr);

            ticks.v += 1;

            if (!result) return std::unexpected(Error{result.error()});

            // For jumps. If jumps start at the end of the IP, this can be removed
            if (advance_ip(instr)) ip.v += 9;

            if (is_io(instr)) {
                return CpuExecution{ContextSwitch::IOSwitch, new_priority};
            }

            if (std::holds_alternative<Instruction::Exit>(instr)) {
                return CpuExecution{ContextSwitch::ProcessTerminated, new_priority};
            }
        
        }

        return CpuExecution{ContextSwitch::QuantumExpired, new_priority};
    }
};

