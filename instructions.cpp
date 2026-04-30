#include "instructions.hpp"
#include <regex>

std::optional<Instruction::ISumT> Instruction::parse_string(const std::string& str) {
    // https://regexr.com/8j8jj
    // Capture #1 - Opcode
    // Capture #2 - Arg 1
    // Capture #3 - Arg 2
    std::regex p(R"(^\s*(\w+)(?:\s+(?:([^,\s;]+)(?:\s*,\s*([^,\s;]+))*))?\s*(?:;.*)?$)");

    std::smatch m;

    if (!std::regex_match(str, m, p)) {
        return std::nullopt;
    }

    std::string op = m[1];
    std::string a1 = m[2];
    std::string a2 = m[3];

    const auto& reg = parse_reg;

    if (op == "incr")           { return lift<Incr>(reg(a1)); }
    if (op == "addi")           { return lift<Addi>(reg(a1), imm(a2)); }
    if (op == "addr")           { return lift<Addr>(reg(a1), reg(a2)); }
    if (op == "pushr")          { return lift<Pushr>(reg(a1)); }
    if (op == "pushi")          { return lift<Pushi>(imm(a1)); }
    if (op == "movi")           { return lift<Movi>(reg(a1), imm(a2)); }
    if (op == "movr")           { return lift<Movr>(reg(a1), reg(a2)); }
    if (op == "movmr")          { return lift<Movmr>(reg(a1), reg(a2)); }
    if (op == "movrm")          { return lift<Movrm>(reg(a1), reg(a2)); }
    if (op == "movmm")          { return lift<Movmm>(reg(a1), reg(a2)); }
    if (op == "printr")         { return lift<Printr>(reg(a1)); }
    if (op == "printm")         { return lift<Printm>(reg(a1)); }
    if (op == "printcr")        { return lift<Printcr>(reg(a1)); }
    if (op == "printcm")        { return lift<Printcm>(reg(a1)); }
    if (op == "jmp")            { return lift<Jmp>(reg(a1)); }
    if (op == "jmpi")           { return lift<Jmpi>(rel(a1)); }
    if (op == "jmpa")           { return lift<Jmpa>(abs(a1)); }
    if (op == "cmpi")           { return lift<Cmpi>(reg(a1), imm(a2)); }
    if (op == "cmpr")           { return lift<Cmpr>(reg(a1), reg(a2)); }
    if (op == "jlt")            { return lift<Jlt>(reg(a1)); }
    if (op == "jlti")           { return lift<Jlti>(rel(a1)); }
    if (op == "jlta")           { return lift<Jlta>(abs(a1)); }
    if (op == "jgt")            { return lift<Jgt>(reg(a1)); }
    if (op == "jgti")           { return lift<Jgti>(rel(a1)); }
    if (op == "jgta")           { return lift<Jgta>(abs(a1)); }
    if (op == "je")             { return lift<Je>(reg(a1)); }
    if (op == "jei")            { return lift<Jei>(rel(a1)); }
    if (op == "jea")            { return lift<Jea>(abs(a1)); }
    if (op == "call")           { return lift<Call>(reg(a1)); }
    if (op == "callm")          { return lift<Callm>(reg(a1)); }
    if (op == "ret")            { return Ret{}; }
    if (op == "exit")           { return Exit{}; }
    if (op == "popr")           { return lift<Popr>(reg(a1)); }
    if (op == "popm")           { return lift<Popm>(reg(a1)); }
    if (op == "sleep")          { return lift<Sleep>(reg(a1)); }
    if (op == "input")          { return lift<Input>(reg(a1)); }
    if (op == "inputc")         { return lift<Inputc>(reg(a1)); }
    if (op == "setpriority")    { return lift<SetPriority>(reg(a1)); }
    if (op == "setpriorityi")   { return lift<SetPriorityI>(imm(a1)); }
    if (op == "alloc")          { return lift<Alloc>(reg(a1), reg(a2)); }
    if (op == "freememory")     { return lift<FreeMemory>(reg(a1)); }

    return std::nullopt;
}

Instruction::InstructionBytes Instruction::to_bytes(const Instruction::ISumT& inst) {
    InstructionBytes bytes{};
    bytes[0] = static_cast<uint8_t>(inst.index());

    uint32_t a1 = 0, a2 = 0;

    std::visit(overloads {
        [&](const Addi& i)         { a1 = i.r; a2 = i.i.v; },
        [&](const Movi& i)         { a1 = i.r; a2 = i.i.v; },
        [&](const Cmpi& i)         { a1 = i.r; a2 = i.i.v; },
        [&](const Addr& i)         { a1 = i.r1; a2 = i.r2; },
        [&](const Movr& i)         { a1 = i.r1; a2 = i.r2; },
        [&](const Movmr& i)        { a1 = i.r1; a2 = i.r2; },
        [&](const Movrm& i)        { a1 = i.r1; a2 = i.r2; },
        [&](const Movmm& i)        { a1 = i.r1; a2 = i.r2; },
        [&](const Cmpr& i)         { a1 = i.r1; a2 = i.r2; },
        [&](const Pushi& i)        { a1 = i.i.v; },
        [&](const Jmpi& i)         { a1 = static_cast<uint32_t>(i.addr.v); },
        [&](const Jmpa& i)         { a1 = i.addr.v; },
        [&](const Jlti& i)         { a1 = static_cast<uint32_t>(i.addr.v); },
        [&](const Jlta& i)         { a1 = i.addr.v; },
        [&](const Jgti& i)         { a1 = static_cast<uint32_t>(i.addr.v); },
        [&](const Jgta& i)         { a1 = i.addr.v; },
        [&](const Jei& i)          { a1 = static_cast<uint32_t>(i.addr.v); },
        [&](const Jea& i)          { a1 = i.addr.v; },
        [&](const SetPriorityI& i) { a1 = i.i.v; },
        [&](const Incr& i)         { a1 = i.r; },
        [&](const Pushr& i)        { a1 = i.r; },
        [&](const Printr& i)       { a1 = i.r; },
        [&](const Printm& i)       { a1 = i.r; },
        [&](const Printcr& i)      { a1 = i.r; },
        [&](const Printcm& i)      { a1 = i.r; },
        [&](const Jmp& i)          { a1 = i.r; },
        [&](const Jlt& i)          { a1 = i.r; },
        [&](const Jgt& i)          { a1 = i.r; },
        [&](const Je& i)           { a1 = i.r; },
        [&](const Call& i)         { a1 = i.r; },
        [&](const Callm& i)        { a1 = i.r; },
        [&](const Popr& i)         { a1 = i.r; },
        [&](const Popm& i)         { a1 = i.r; },
        [&](const Sleep& i)        { a1 = i.r; },
        [&](const Input& i)        { a1 = i.r; },
        [&](const Inputc& i)       { a1 = i.r; },
        [&](const SetPriority& i)  { a1 = i.r; },
        [&](const Ret&)            {},
        [&](const Exit&)           {},
        [&](const Alloc& i)        { a1 = i.r1; a2 = i.r2; },
        [&](const FreeMemory& i)   { a1 = i.r; },
    }, inst);

    std::memcpy(&bytes[1], &a1, sizeof(a1));
    std::memcpy(&bytes[5], &a2, sizeof(a2));

    return bytes;
}

std::expected<Instruction::ISumT, Instruction::Error> Instruction::from_bytes(const InstructionBytes& bytes) {
    const auto op = bytes[0];
    uint32_t a1, a2;
    std::memcpy(&a1, &bytes[1], sizeof(a1));
    std::memcpy(&a2, &bytes[5], sizeof(a2));

    auto r = [](uint32_t v) { return static_cast<Register>(v); };

    switch (static_cast<Opcode>(op)) {
        case Opcode::Incr:         return Incr        { r(a1) };
        case Opcode::Addi:         return Addi        { r(a1), Immediate{a2} };
        case Opcode::Addr:         return Addr        { r(a1), r(a2) };
        case Opcode::Pushr:        return Pushr       { r(a1) };
        case Opcode::Pushi:        return Pushi       { Immediate{a1} };
        case Opcode::Movi:         return Movi        { r(a1), Immediate{a2} };
        case Opcode::Movr:         return Movr        { r(a1), r(a2) };
        case Opcode::Movmr:        return Movmr       { r(a1), r(a2) };
        case Opcode::Movrm:        return Movrm       { r(a1), r(a2) };
        case Opcode::Movmm:        return Movmm       { r(a1), r(a2) };
        case Opcode::Printr:       return Printr      { r(a1) };
        case Opcode::Printm:       return Printm      { r(a1) };
        case Opcode::Printcr:      return Printcr     { r(a1) };
        case Opcode::Printcm:      return Printcm     { r(a1) };
        case Opcode::Jmp:          return Jmp         { r(a1) };
        case Opcode::Jmpi:         return Jmpi        { RelativeAddress{static_cast<int32_t>(a1)} };
        case Opcode::Jmpa:         return Jmpa        { AbsoluteAddress{a1} };
        case Opcode::Cmpi:         return Cmpi        { r(a1), Immediate{a2} };
        case Opcode::Cmpr:         return Cmpr        { r(a1), r(a2) };
        case Opcode::Jlt:          return Jlt         { r(a1) };
        case Opcode::Jlti:         return Jlti        { RelativeAddress{static_cast<int32_t>(a1)} };
        case Opcode::Jlta:         return Jlta        { AbsoluteAddress{a1} };
        case Opcode::Jgt:          return Jgt         { r(a1) };
        case Opcode::Jgti:         return Jgti        { RelativeAddress{static_cast<int32_t>(a1)} };
        case Opcode::Jgta:         return Jgta        { AbsoluteAddress{a1} };
        case Opcode::Je:           return Je          { r(a1) };
        case Opcode::Jei:          return Jei         { RelativeAddress{static_cast<int32_t>(a1)} };
        case Opcode::Jea:          return Jea         { AbsoluteAddress{a1} };
        case Opcode::Call:         return Call        { r(a1) };
        case Opcode::Callm:        return Callm       { r(a1) };
        case Opcode::Ret:          return Ret         {};
        case Opcode::Exit:         return Exit        {};
        case Opcode::Popr:         return Popr        { r(a1) };
        case Opcode::Popm:         return Popm        { r(a1) };
        case Opcode::Sleep:        return Sleep       { r(a1) };
        case Opcode::Input:        return Input       { r(a1) };
        case Opcode::Inputc:       return Inputc      { r(a1) };
        case Opcode::SetPriority:  return SetPriority { r(a1) };
        case Opcode::SetPriorityI: return SetPriorityI{ Immediate{a1} };
        case Opcode::Alloc:        return Alloc       { r(a1), r(a2) };
        case Opcode::FreeMemory:   return FreeMemory  { r(a1) };
        default: return std::unexpected(Error::InvalidOpcode);
    }
}