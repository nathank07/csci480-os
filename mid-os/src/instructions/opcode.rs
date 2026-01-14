use std::u8;

use regex::{Regex, bytes};

use crate::cpu::cpu::Register;

#[derive(Debug)]
pub struct AbsoluteAddress(pub u32);
#[derive(Debug)]
pub struct RelativeAddress(pub i32);
#[derive(Debug)]
pub enum OpcodeConstant {
    Number(i32),
    Letter(u32),
}

enum Opcode {
    Incr, Addi, Addr, Pushr, Pushi, Movi, Movr, Movmr,
    Movrm, Movmm, Printr, Printm, Printcr, Printcm, Jmp, Jmpi, Jmpa, Cmpi, Cmpr,
    Jlt, Jlti, Jlta, Jgt, Jgti, Jgta, Je, Jei, Jea, Call, Callm,
    Ret, Exit, Popr, Popm, Sleep, Input, Inputc, SetPriority, SetPriorityI,
}

impl Opcode {
    pub fn from_u8(v: u8) -> Option<Self> {
        if v <= Opcode::SetPriorityI as u8 {
            Some(unsafe { std::mem::transmute(v) })
        } else {
            None
        }
    }
}

#[derive(Debug)]
pub enum Instruction {
    Incr(Register),
    Addi(Register, OpcodeConstant),
    Addr(Register, Register),
    Pushr(Register),
    Pushi(OpcodeConstant),
    Movi(Register, OpcodeConstant),
    Movr(Register, Register),
    Movmr(Register, Register),
    Movrm(Register, Register),
    Movmm(Register, Register),
    Printr(Register),
    Printm(Register),
    Printcr(Register),
    Printcm(Register),
    Jmp(Register),
    Jmpi(RelativeAddress),
    Jmpa(AbsoluteAddress),
    Cmpi(Register, OpcodeConstant),
    Cmpr(Register, Register),
    Jlt(Register),
    Jlti(OpcodeConstant),
    Jlta(AbsoluteAddress),
    Jgt(Register),
    Jgti(RelativeAddress),
    Jgta(RelativeAddress),
    Je(Register),
    Jei(RelativeAddress),
    Jea(AbsoluteAddress),
    Call(Register),
    Callm(Register),
    Ret,
    Exit,
    Popr(Register),
    Popm(Register),
    Sleep(Register),
    Input(Register),
    Inputc(Register),
    SetPriority(Register),
    SetPriorityI(OpcodeConstant),
}

impl Instruction {
    pub fn parse_string(line: &str) -> Option<Instruction> {
        // https://regexr.com/8j8jj
        // Capture #1 - Opcode
        // Capture #2 - Arg 1
        // Capture #3 - Arg 2
        let re = Regex::new(r"^\s*(\w+)(?:\s+(?:([^,\s;]+)(?:\s*,\s*([^,\s;]+))*))?\s*(?:;.*)?$").unwrap();
        let captures = re.captures(line)?;

        let opcode = captures.get(1)?.as_str().to_lowercase();
        let arg1 = captures.get(2).map(|m| m.as_str());
        let arg2 = captures.get(3).map(|m| m.as_str());

        let instr = match opcode.as_str() {
            "incr"    => Self::Incr(Self::parse_register(arg1?)?),
            "addi"    => Self::Addi(Self::parse_register(arg1?)?, Self::parse_constant(arg2?)?),
            "addr"    => Self::Addr(Self::parse_register(arg1?)?, Self::parse_register(arg2?)?),
            "pushr"   => Self::Pushr(Self::parse_register(arg1?)?),
            "pushi"   => Self::Pushi(Self::parse_constant(arg1?)?),
            "movi"    => Self::Movi(Self::parse_register(arg1?)?, Self::parse_constant(arg2?)?),
            "movr"    => Self::Movr(Self::parse_register(arg1?)?, Self::parse_register(arg2?)?),
            "movmr"   => Self::Movmr(Self::parse_register(arg1?)?, Self::parse_register(arg2?)?),
            "movrm"   => Self::Movrm(Self::parse_register(arg1?)?, Self::parse_register(arg2?)?),
            "movmm"   => Self::Movmm(Self::parse_register(arg1?)?, Self::parse_register(arg2?)?),
            "printr"  => Self::Printr(Self::parse_register(arg1?)?),
            "printm"  => Self::Printm(Self::parse_register(arg1?)?),
            "printcr" => Self::Printcr(Self::parse_register(arg1?)?),
            "printcm" => Self::Printcm(Self::parse_register(arg1?)?),
            "jmp"     => Self::Jmp(Self::parse_register(arg1?)?),
            "jmpi"    => Self::Jmpi(Self::parse_relative_address(arg1?)?),
            "jmpa"    => Self::Jmpa(Self::parse_absolute_address(arg1?)?),
            "cmpi"    => Self::Cmpi(Self::parse_register(arg1?)?, Self::parse_constant(arg2?)?),
            "cmpr"    => Self::Cmpr(Self::parse_register(arg1?)?, Self::parse_register(arg2?)?),
            "jlt"     => Self::Jlt(Self::parse_register(arg1?)?),
            "jlti"    => Self::Jlti(Self::parse_constant(arg1?)?),
            "jlta"    => Self::Jlta(Self::parse_absolute_address(arg1?)?),
            "jgt"     => Self::Jgt(Self::parse_register(arg1?)?),
            "jgti"    => Self::Jgti(Self::parse_relative_address(arg1?)?),
            "jgta"    => Self::Jgta(Self::parse_relative_address(arg1?)?),
            "je"      => Self::Je(Self::parse_register(arg1?)?),
            "jei"     => Self::Jei(Self::parse_relative_address(arg1?)?),
            "jea"     => Self::Jea(Self::parse_absolute_address(arg1?)?),
            "call"    => Self::Call(Self::parse_register(arg1?)?),
            "callm"   => Self::Callm(Self::parse_register(arg1?)?),
            "ret"     => Self::Ret,
            "exit"    => Self::Exit,
            "popr"    => Self::Popr(Self::parse_register(arg1?)?),
            "popm"    => Self::Popm(Self::parse_register(arg1?)?),
            "sleep"   => Self::Sleep(Self::parse_register(arg1?)?),
            "input"   => Self::Input(Self::parse_register(arg1?)?),
            "inputc"  => Self::Inputc(Self::parse_register(arg1?)?),
            "setpriority" => Self::SetPriority(Self::parse_register(arg1?)?),
            "setpriorityi" => Self::SetPriorityI(Self::parse_constant(arg1?)?),
            _ => return None,
        };
        
        Some(instr)
    }

    fn parse_register(s: &str) -> Option<Register> {
        if s.to_lowercase().starts_with('r') && s.len() > 1 {
            s[1..].parse::<u32>().ok().and_then(Register::new)
        } else {
            None
        }
    }

    fn parse_constant(s: &str) -> Option<OpcodeConstant> {
        let mut chars = s.chars();
        
        match chars.next() {
            Some('$') => chars.next().map(|c| OpcodeConstant::Letter(c as u32)),
            Some('#') => s[1..].parse::<i32>().ok().map(OpcodeConstant::Number),
            _ => None
        }
    }

    fn parse_absolute_address(s: &str) -> Option<AbsoluteAddress> {
        if s.to_lowercase().starts_with('#') {
            s[1..].parse::<u32>().ok().map(AbsoluteAddress)
        } else {
            None
        }
    }

    fn parse_relative_address(s: &str) -> Option<RelativeAddress> {
        if s.to_lowercase().starts_with('#') {
            s[1..].parse::<i32>().ok().map(RelativeAddress)
        } else {
            None
        }
    }

    pub fn get_instruction_as_bytes(&self) -> [u8; 9] {
        fn get_c (c: &OpcodeConstant) -> u32 {
            match c {
                OpcodeConstant::Letter(val) => *val as u32,
                OpcodeConstant::Number(val) => *val as u32,
            }
        }

        fn get_r (r: &Register) -> u32 {
            r.0
        }

        fn get_rel (a: &RelativeAddress) -> u32 {
            a.0 as u32
        }

        fn get_abs (a: &AbsoluteAddress) -> u32 {
            a.0
        }

        let (opcode, arg1, arg2): (u8, u32, u32) = match self {
            Self::Incr(r)       =>   (Opcode::Incr    as u8,      get_r(r),     0),
            Self::Addi(r, c)    =>   (Opcode::Addi    as u8,      get_r(r),     get_c(c)),
            Self::Addr(r1, r2)  =>   (Opcode::Addr    as u8,      get_r(r1),    get_r(r2)),
            Self::Pushr(r)      =>   (Opcode::Pushr   as u8,      get_r(r),     0),
            Self::Pushi(c)      =>   (Opcode::Pushi   as u8,      get_c(c),     0),
            Self::Movi(r, c)    =>   (Opcode::Movi    as u8,      get_r(r),     get_c(c)),
            Self::Movr(r1, r2)  =>   (Opcode::Movr    as u8,      get_r(r1),    get_r(r2)),
            Self::Movmr(r1, r2) =>   (Opcode::Movmr   as u8,      get_r(r1),    get_r(r2)),
            Self::Movrm(r1, r2) =>   (Opcode::Movrm   as u8,      get_r(r1),    get_r(r2)),
            Self::Movmm(r1, r2) =>   (Opcode::Movmm   as u8,      get_r(r1),    get_r(r2)),
            Self::Printr(r)     =>   (Opcode::Printr  as u8,      get_r(r),     0),
            Self::Printcr(r)    =>   (Opcode::Printcr as u8,      get_r(r),     0),
            Self::Printcm(r)    =>   (Opcode::Printcm as u8,      get_r(r),     0),
            Self::Printm(r)     =>   (Opcode::Printm  as u8,      get_r(r),     0),
            Self::Jmp(r)        =>   (Opcode::Jmp     as u8,      get_r(r),     0),
            Self::Jmpi(rel)     =>   (Opcode::Jmpi    as u8,      get_rel(rel), 0),
            Self::Jmpa(abs)     =>   (Opcode::Jmpa    as u8,      get_abs(abs), 0),
            Self::Cmpi(r, c)    =>   (Opcode::Cmpi    as u8,      get_r(r),     get_c(c)),
            Self::Cmpr(r1, r2)  =>   (Opcode::Cmpr    as u8,      get_r(r1),    get_r(r2)),
            Self::Jlt(r)        =>   (Opcode::Jlt     as u8,      get_r(r),     0),
            Self::Jlti(c)       =>   (Opcode::Jlti    as u8,      get_c(c),     0),
            Self::Jlta(abs)     =>   (Opcode::Jlta    as u8,      get_abs(abs), 0),
            Self::Jgt(r)        =>   (Opcode::Jgt     as u8,      get_r(r),     0),
            Self::Jgti(rel)     =>   (Opcode::Jgti    as u8,      get_rel(rel), 0),
            Self::Jgta(rel)     =>   (Opcode::Jgta    as u8,      get_rel(rel), 0),
            Self::Je(r)         =>   (Opcode::Je      as u8,      get_r(r),     0),
            Self::Jei(rel)      =>   (Opcode::Jei     as u8,      get_rel(rel), 0),
            Self::Jea(abs)      =>   (Opcode::Jea     as u8,      get_abs(abs), 0),
            Self::Call(r)       =>   (Opcode::Call    as u8,      get_r(r),     0),
            Self::Callm(r)      =>   (Opcode::Callm   as u8,      get_r(r),     0),
            Self::Ret           =>   (Opcode::Ret     as u8,      0,            0),
            Self::Exit          =>   (Opcode::Exit    as u8,      0,            0),
            Self::Popr(r)       =>   (Opcode::Popr    as u8,      get_r(r),     0),
            Self::Popm(r)       =>   (Opcode::Popm    as u8,      get_r(r),     0),
            Self::Sleep(r)      =>   (Opcode::Sleep   as u8,      get_r(r),     0),
            Self::Input(r)      =>   (Opcode::Input   as u8,      get_r(r),     0),
            Self::Inputc(r)     =>   (Opcode::Inputc  as u8,      get_r(r),     0),
            Self::SetPriority(r) =>  (Opcode::SetPriority  as u8, get_r(r),     0),
            Self::SetPriorityI(c) => (Opcode::SetPriorityI as u8, get_c(c),     0),
        };

        let mut bytes = [0u8; 9];

        bytes[0] = opcode;
        let b1 = arg1.to_le_bytes();
        let b2 = arg2.to_le_bytes();

        bytes[1..5].copy_from_slice(&b1);
        bytes[5..9].copy_from_slice(&b2);

        bytes
    }

    pub fn from_bytes(bytes: [u8; 9]) -> Option<Instruction> {
        let opcode = Opcode::from_u8(bytes[0])?;
        let arg1 = u32::from_le_bytes([bytes[1], bytes[2], bytes[3], bytes[4]]);
        let arg2 = u32::from_le_bytes([bytes[5], bytes[6], bytes[7], bytes[8]]);

        match opcode {
            Opcode::Incr => Some(Instruction::Incr(Register(arg1))),
            Opcode::Addi => Some(Instruction::Addi(Register(arg1), OpcodeConstant::Number(arg2 as i32))),
            Opcode::Addr => Some(Instruction::Addr(Register(arg1), Register(arg2))),
            Opcode::Pushr => Some(Instruction::Pushr(Register(arg1))),
            Opcode::Pushi => Some(Instruction::Pushi(OpcodeConstant::Number(arg1 as i32))),
            Opcode::Movi => Some(Instruction::Movi(Register(arg1), OpcodeConstant::Number(arg2 as i32))),
            Opcode::Movr => Some(Instruction::Movr(Register(arg1), Register(arg2))),
            Opcode::Movmr => Some(Instruction::Movmr(Register(arg1), Register(arg2))),
            Opcode::Movrm => Some(Instruction::Movrm(Register(arg1), Register(arg2))),
            Opcode::Movmm => Some(Instruction::Movmm(Register(arg1), Register(arg2))),
            Opcode::Printr => Some(Instruction::Printr(Register(arg1))),
            Opcode::Printm => Some(Instruction::Printm(Register(arg1))),
            Opcode::Printcr => Some(Instruction::Printcr(Register(arg1))),
            Opcode::Printcm => Some(Instruction::Printcm(Register(arg1))),
            Opcode::Jmp => Some(Instruction::Jmp(Register(arg1))),
            Opcode::Jmpi => Some(Instruction::Jmpi(RelativeAddress(arg1 as i32))),
            Opcode::Jmpa => Some(Instruction::Jmpa(AbsoluteAddress(arg1))),
            Opcode::Cmpi => Some(Instruction::Cmpi(Register(arg1), OpcodeConstant::Number(arg2 as i32))),
            Opcode::Cmpr => Some(Instruction::Cmpr(Register(arg1), Register(arg2))),
            Opcode::Jlt => Some(Instruction::Jlt(Register(arg1))),
            Opcode::Jlti => Some(Instruction::Jlti(OpcodeConstant::Number(arg1 as i32))),
            Opcode::Jlta => Some(Instruction::Jlta(AbsoluteAddress(arg1))),
            Opcode::Jgt => Some(Instruction::Jgt(Register(arg1))),
            Opcode::Jgti => Some(Instruction::Jgti(RelativeAddress(arg1 as i32))),
            Opcode::Jgta => Some(Instruction::Jgta(RelativeAddress(arg1 as i32))),
            Opcode::Je => Some(Instruction::Je(Register(arg1))),
            Opcode::Jei => Some(Instruction::Jei(RelativeAddress(arg1 as i32))),
            Opcode::Jea => Some(Instruction::Jea(AbsoluteAddress(arg1))),
            Opcode::Call => Some(Instruction::Call(Register(arg1))),
            Opcode::Callm => Some(Instruction::Callm(Register(arg1))),
            Opcode::Ret => Some(Instruction::Ret),
            Opcode::Exit => Some(Instruction::Exit),
            Opcode::Popr => Some(Instruction::Popr(Register(arg1))),
            Opcode::Popm => Some(Instruction::Popm(Register(arg1))),
            Opcode::Sleep => Some(Instruction::Sleep(Register(arg1))),
            Opcode::Input => Some(Instruction::Input(Register(arg1))),
            Opcode::Inputc => Some(Instruction::Inputc(Register(arg1))),
            Opcode::SetPriority => Some(Instruction::SetPriority(Register(arg1))),
            Opcode::SetPriorityI => Some(Instruction::SetPriorityI(OpcodeConstant::Number(arg1 as i32))),
        }
    }

    
}
