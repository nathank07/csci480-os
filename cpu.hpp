#pragma once

#include "instructions.hpp"
#include "memory.hpp"
#include "utils.hpp"
#include <optional>
#include <cstdint>
#include <variant>
#include <iostream>


class CPU {
public:

    using Register = Instruction::Register;

    CPU() : clock{0}, sleep_state{Sleep::Disabled{}},
            registers{}, ip{0}, pid{0}, sp{0}, mem_start{0},
            sign_flag{true}, zero_flag{false} {}

private:

    struct Sleep {
        struct Cycles { uint32_t v; };
        struct Indefinite {};
        struct Disabled {};

        using State = std::variant<Cycles, Indefinite, Disabled>;
    };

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
    struct ClockTicks         { uint32_t v; };
    
    ClockTicks clock;
    Sleep::State sleep_state = Sleep::Disabled{};
    
    std::array<uint32_t, 10> registers; // r1-10
    InstructionPointer ip; // r11
    ProcessId pid;         // r12
    StackPointer sp;       // r13
    MemoryStart mem_start; // r14

    bool sign_flag = false;
    bool zero_flag = false;

    uint32_t& mut_reg(Register r) {
        if (r <= Register::R10) { return registers[r - 1]; }
        if (r == Register::R11) { return ip.v; };
        if (r == Register::R12) { return pid.v; };
        if (r == Register::R13) { return sp.v; };
        if (r == Register::R14) { return mem_start.v; };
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

    using AA = Instruction::AbsoluteAddress;
    using RA = Instruction::RelativeAddress;
    using Imm = Instruction::Immediate;

    void incr(Register r) { mut_reg(r) += 1; }
    void addi(Register r, Imm i) { mut_reg(r) += i.v; }
    void addr(Register r1, Register r2) { mut_reg(r1) += read_reg(r2); }
    auto pushr(Register r, auto& m) {
        return m.push_stack(read_reg(r))
            .transform([&]() { sp.v += 4; });
    }
    auto pushi(Imm i, auto& m) {
        return m.push_stack(i.v)
            .transform([&]() { sp.v += 4; });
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
        auto v = read_reg(r2);
        return m.write_raw(read_reg(r1), reg_bytes(r2));
    }
    auto movmm(Register r1, Register r2, auto& m) {
        return m.read_raw(read_reg(r2), 4)
            .and_then([&](auto&& bytes) {
                return m.write_raw(read_reg(r1), bytes);
            });
    }
    void printr(Register r) { std::cout << std::hex << read_reg(r); }
    auto printm(Register r, auto& m) {
        return m.read_raw(read_reg(r), 1)
            .transform([&](auto&& bytes) {
                std::cout << std::hex << bytes[0];
            });
    }
    void printcr(Register r) { std::cout << static_cast<char>(read_reg(r)); }
    auto printcm(Register r, auto& m) {
        return m.read_raw(read_reg(r), 1)
            .transform([&](auto&& val) {
                std::cout << static_cast<char>(val[0]);
            });
    }
    void jmp(Register r) { jmpa(AA{read_reg(r)}); }
    void jmpi(RA address) { jmpa(get_abs(address)); }
    void jmpa(AA address) { ip.v = address.v; }
    // subs i from r for some reason
    void cmpi(Register r, Imm i) {
        const auto f = [&](uint32_t v) -> Flag::State {
            if (v < i.v) { return Flag::Negative{}; }
            if (v > i.v) { return Flag::Positive{}; }
            return Flag::Zero{};
        }(read_reg(r));

        set_flag(f);

        mut_reg(r) -= i.v;
    }
    void cmpr(Register r1, Register r2) { cmpi(r1, Imm{ read_reg(r2) }); }

    void jmpif(Register r, Flag::State if_flag) { jmpifa(AA{read_reg(r)}, if_flag); }
    void jmpifi(RA address, Flag::State if_flag) { jmpifa(get_abs(address), if_flag); }
    void jmpifa(AA address, Flag::State if_flag) {
        if (if_flag.index() != get_flag().index()) return;
        jmpa(address);
    }
    auto call(Register r, auto& m) {
        return m.push_stack(ip.v + 9)
            .transform([&]() {
                ip.v += read_reg(r);
            });
    }
    auto callm(Register r, auto& m) {
        return m.push_stack(ip.v + 9)
            .and_then([&]() {
                return m.read_raw(read_reg(r), 4);
            })
            .transform([&](auto&& bytes) {
                uint32_t v;
                std::memcpy(&v, bytes.data(), 4);
                ip.v += v;
            });
    }
    auto ret(auto& m) {
        return m.pop_stack()
            .transform([&](uint32_t ret_addr) {
                ip.v = ret_addr;
            });
    }

    auto popr(Register r, auto& m) {
        return m.pop_stack()
            .transform([&](uint32_t value) {
                mut_reg(r) = value;
            });
    }
    auto popm(Register r, auto& m) {
        return m.pop_stack()
            .and_then([&](uint32_t value) {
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
        uint32_t result = 0;
        char v;
        for (int i = 0; i < 4 && o.get(v); i++) {
            result |= (static_cast<uint32_t>(static_cast<uint8_t>(v)) << (i * 8));
        }
        mut_reg(r) = result;
    }

    void inputc(Register r, std::istream& o) {
        char c = 0;
        o.get(c);
        mut_reg(r) = static_cast<uint32_t>(static_cast<uint8_t>(c));
    }

    void set_priority(Register r, auto& m) { }
    void set_priority_imm(Imm i, auto& m) { }

public:

    struct CharEncodingError {};

    template <std::size_t S, std::size_t C, std::size_t G, std::size_t St>
    using Error = std::variant<CharEncodingError, Instruction::Error, typename MemoryManager<S, C, G, St>::Error>;

    template <std::size_t S, std::size_t C, std::size_t G, std::size_t St>
    inline std::expected<void, Error<S, C, G, St>> execute(MemoryManager<S, C, G, St>& m, std::istream& input) {

        using E = Error<S, C, G, St>;
        using Ok = std::expected<void, E>;
        using MemE = typename MemoryManager<S, C, G, St>::Error;

        auto ok = []() -> Ok { return {}; };
        auto try_mem = [](auto res) -> Ok {
            if (!res) return std::unexpected(E{res.error()});
            return {};
        };

        for(;;) {

            if (std::holds_alternative<Sleep::Indefinite>(sleep_state)) {
                return {};
            }

            const auto sleeping = overloads {
                [&](Sleep::Disabled&) { return false; },
                [&](Sleep::Indefinite) { return false; }, // handled by top if statement
                [&](Sleep::Cycles& v) {
                    if (v.v == 0) {
                        sleep_state = Sleep::Disabled{};
                        return false;
                    } else {
                        sleep_state = Sleep::Cycles{v.v - 1};
                        clock.v += 1;
                    }
                    return true;
                }
            };

            if (std::visit(sleeping, sleep_state)) {
                continue;
            }

            auto bytes_res = m.read_instr(ip.v);
            if (!bytes_res) return std::unexpected(E{bytes_res.error()});

            auto instr_res = Instruction::from_bytes(*bytes_res);
            if (!instr_res) return std::unexpected(E{instr_res.error()});
            auto instr = *instr_res;

            // Jump/IP instructions - avoid advancing ip
            Ok jump_err = ok();
            auto is_jump = overloads {
                [&](Instruction::Jmp& i)   { jmp(i.r); return true; },
                [&](Instruction::Jmpi& i)  { jmpi(i.addr); return true; },
                [&](Instruction::Jmpa& i)  { jmpa(i.addr); return true; },
                [&](Instruction::Jlt& i)   { jmpif(i.r, Flag::Negative{}); return true; },
                [&](Instruction::Jlti& i)  { jmpifi(i.addr, Flag::Negative{}); return true; },
                [&](Instruction::Jlta& i)  { jmpifa(i.addr, Flag::Negative{}); return true; },
                [&](Instruction::Jgt& i)   { jmpif(i.r, Flag::Positive{}); return true; },
                [&](Instruction::Jgti& i)  { jmpifi(i.addr, Flag::Positive{}); return true; },
                [&](Instruction::Jgta& i)  { jmpifa(i.addr, Flag::Positive{}); return true; },
                [&](Instruction::Je& i)    { jmpif(i.r, Flag::Zero{}); return true; },
                [&](Instruction::Jei& i)   { jmpifi(i.addr, Flag::Zero{}); return true; },
                [&](Instruction::Jea& i)   { jmpifa(i.addr, Flag::Zero{}); return true; },
                [&](Instruction::Call& i)   -> bool {
                    jump_err = try_mem(call(i.r, m));
                    return true;
                },
                [&](Instruction::Callm& i)  -> bool {
                    jump_err = try_mem(callm(i.r, m));
                    return true;
                },
                [&](Instruction::Ret&)      -> bool {
                    jump_err = try_mem(ret(m));
                    return true;
                },
                [&](auto&&) { return false; }
            };

            if (std::visit(is_jump, instr)) {
                if (!jump_err) return jump_err;
                clock.v += 1;
                continue;
            }

            auto result = std::visit(overloads {
                [&](Instruction::Incr& i)         -> Ok { incr(i.r); return ok(); },
                [&](Instruction::Addi& i)         -> Ok { addi(i.r, i.i); return ok(); },
                [&](Instruction::Addr& i)         -> Ok { addr(i.r1, i.r2); return ok(); },
                [&](Instruction::Pushr& i)        -> Ok { return try_mem(pushr(i.r, m)); },
                [&](Instruction::Pushi& i)        -> Ok { return try_mem(pushi(i.i, m)); },
                [&](Instruction::Movi& i)         -> Ok { movi(i.r, i.i); return ok(); },
                [&](Instruction::Movr& i)         -> Ok { movr(i.r1, i.r2); return ok(); },
                [&](Instruction::Movmr& i)        -> Ok { return try_mem(movmr(i.r1, i.r2, m)); },
                [&](Instruction::Movrm& i)        -> Ok { return try_mem(movrm(i.r1, i.r2, m)); },
                [&](Instruction::Movmm& i)        -> Ok { return try_mem(movmm(i.r1, i.r2, m)); },
                [&](Instruction::Printr& i)       -> Ok { printr(i.r); return ok(); },
                [&](Instruction::Printm& i)       -> Ok { return try_mem(printm(i.r, m)); },
                [&](Instruction::Printcr& i)      -> Ok { printcr(i.r); return ok(); },
                [&](Instruction::Printcm& i)      -> Ok { return try_mem(printcm(i.r, m)); },
                [&](Instruction::Cmpi& i)         -> Ok { cmpi(i.r, i.i); return ok(); },
                [&](Instruction::Cmpr& i)         -> Ok { cmpr(i.r1, i.r2); return ok(); },
                [&](Instruction::Popr& i)         -> Ok { return try_mem(popr(i.r, m)); },
                [&](Instruction::Popm& i)         -> Ok { return try_mem(popm(i.r, m)); },
                [&](Instruction::Sleep& i)        -> Ok { sleep_(i.r); return ok(); },
                [&](Instruction::Input& i)        -> Ok { this->input(i.r, input); return ok(); },
                [&](Instruction::Inputc& i)       -> Ok { inputc(i.r, input); return ok(); },
                [&](Instruction::SetPriority& i)  -> Ok { set_priority(i.r, m); return ok(); },
                [&](Instruction::SetPriorityI& i) -> Ok { set_priority_imm(i.i, m); return ok(); },
                [&](Instruction::Exit&)           -> Ok { clock.v += 1; return ok(); },
                [&](auto&&)                       -> Ok { return ok(); }
            }, instr);

            if (std::holds_alternative<Instruction::Exit>(instr)) {
                return result;
            }

            if (!result) return result;

            clock.v += 1;
            ip.v += 9;
        }
    }
};

