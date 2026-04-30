#pragma once

#include "utils.hpp"
#include <array>
#include <cstdint>
#include <cstring>
#include <variant>
#include <string>
#include <optional>
#include <expected>

namespace Instruction {

    enum class Error {
        InvalidOpcode
    };

    inline std::ostream& operator<<(std::ostream& os, Error e) {
        switch (e) {
            case Error::InvalidOpcode: return os << "InvalidOpcode";
        }
        return os << "Unknown Instruction::Error";
    }

    struct AbsoluteAddress {
        const uint32_t v;
    };

    struct RelativeAddress {
        const int32_t v;
    };

    struct Immediate {
        const uint32_t v;
    };

    enum Register : uint8_t {
        R1 = 1,  R2,  R3,  R4, R5,
        R6,  R7,  R8,  R9, R10,
        R11, R12, R13, R14
    };

    inline std::optional<Register> parse_reg(std::string_view str) {
        if (!str.starts_with('r') && !str.starts_with('R')) return std::nullopt;

        return parse_num<uint8_t>(str.substr(1))
            .and_then([](auto&& v) -> std::optional<Register> {
                if (v < 1 || v > 14) return std::nullopt;
                return static_cast<Register>(v);
            });
    }

    struct Incr         { Register r; };
    struct Addi         { Register r; Immediate i;  };
    struct Addr         { Register r1; Register r2; }; 
    struct Pushr        { Register r;  }; 
    struct Pushi        { Immediate i; }; 
    struct Movi         { Register r;  Immediate i;  };
    struct Movr         { Register r1; Register r2; }; 
    struct Movmr        { Register r1; Register r2; }; 
    struct Movrm        { Register r1; Register r2; }; 
    struct Movmm        { Register r1; Register r2; }; 
    struct Printr       { Register r;  }; 
    struct Printm       { Register r;  }; 
    struct Printcr      { Register r;  }; 
    struct Printcm      { Register r;  }; 
    struct Jmp          { Register r;  }; 
    struct Jmpi         { RelativeAddress addr; }; 
    struct Jmpa         { AbsoluteAddress addr; }; 
    struct Cmpi         { Register r;  Immediate i; }; 
    struct Cmpr         { Register r1; Register r2; }; 
    struct Jlt          { Register r; }; 
    struct Jlti         { RelativeAddress addr; }; 
    struct Jlta         { AbsoluteAddress addr; }; 
    struct Jgt          { Register r; }; 
    struct Jgti         { RelativeAddress addr; }; 
    struct Jgta         { AbsoluteAddress addr; }; 
    struct Je           { Register r; }; 
    struct Jei          { RelativeAddress addr; }; 
    struct Jea          { AbsoluteAddress addr; }; 
    struct Call         { Register r; }; 
    struct Callm        { Register r; }; 
    struct Ret          { }; 
    struct Exit         { }; 
    struct Popr         { Register r;  }; 
    struct Popm         { Register r;  }; 
    struct Sleep        { Register r;  }; 
    struct Input        { Register r;  }; 
    struct Inputc       { Register r;  }; 
    struct SetPriority  { Register r;  }; 
    struct SetPriorityI { Immediate i; }; 
    struct Alloc        { Register r1; Register r2; };
    struct FreeMemory   { Register r; };

    using ISumT = std::variant<
        Incr, Addi, Addr, Pushr, Pushi, Movi, Movr, 
        Movmr, Movrm, Movmm, Printr, Printm, Printcr, 
        Printcm, Jmp, Jmpi, Jmpa, Cmpi, Cmpr, Jlt, Jlti, 
        Jlta, Jgt, Jgti, Jgta, Je, Jei, Jea, Call, Callm, 
        Ret, Exit, Popr, Popm, Sleep, Input, Inputc, 
        SetPriority, SetPriorityI, Alloc, FreeMemory
    >;

    enum class Opcode {
        Incr, Addi, Addr, Pushr, Pushi, Movi, Movr, 
        Movmr, Movrm, Movmm, Printr, Printm, Printcr, 
        Printcm, Jmp, Jmpi, Jmpa, Cmpi, Cmpr, Jlt, Jlti, 
        Jlta, Jgt, Jgti, Jgta, Je, Jei, Jea, Call, Callm, 
        Ret, Exit, Popr, Popm, Sleep, Input, Inputc, 
        SetPriority, SetPriorityI, Alloc, FreeMemory
    };

    inline std::optional<AbsoluteAddress> abs(std::string_view str) {
        if (!str.starts_with('#')) return std::nullopt;

        return parse_num<uint32_t>(str.substr(1))
            .transform([](auto&& i) {
                return AbsoluteAddress { i };
            });
    }

    inline std::optional<RelativeAddress> rel(std::string_view str) {
        if (!str.starts_with('#')) return std::nullopt;

        return parse_num<int32_t>(str.substr(1))
            .transform([](auto&& i) {
                return RelativeAddress { i };
            });
    }

    inline std::optional<Immediate> imm(std::string_view str) {
        if (str.starts_with('@')) {
            if (str.length() == 1) return std::nullopt;
            return Immediate{ static_cast<uint32_t>(str.substr(1)[0]) };
        }

        if (!str.starts_with('#') && !str.starts_with('$'))
            return std::nullopt;

        return parse_num<int32_t>(str.substr(1))
            .transform([](auto&& i) {
                return Immediate { static_cast<uint32_t>(i) };
            });
    }

    std::optional<ISumT> parse_string(const std::string& str);

    using InstructionBytes = std::array<uint8_t, 9>;

    InstructionBytes to_bytes(const ISumT& inst);

    // its a little unnecessary to make this std::expected but it
    // helps with monadic chaining in other parts of the codebase
    std::expected<ISumT, Error> from_bytes(const InstructionBytes& bytes);

    
};
