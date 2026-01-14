use std::u8;

use regex::{Regex};

use crate::cpu::cpu::{InstructionPointer, Register};

#[derive(Debug)]
pub struct AbsoluteAddress(pub u32);
#[derive(Debug)]
pub struct RelativeAddress(pub i32);
#[derive(Debug)]
pub struct OpcodeConstant(pub u32);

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
    Jlti(RelativeAddress),
    Jlta(AbsoluteAddress),
    Jgt(Register),
    Jgti(RelativeAddress),
    Jgta(AbsoluteAddress),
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
            "jlti"    => Self::Jlti(Self::parse_relative_address(arg1?)?),
            "jlta"    => Self::Jlta(Self::parse_absolute_address(arg1?)?),
            "jgt"     => Self::Jgt(Self::parse_register(arg1?)?),
            "jgti"    => Self::Jgti(Self::parse_relative_address(arg1?)?),
            "jgta"    => Self::Jgta(Self::parse_absolute_address(arg1?)?),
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
            Some('$') => chars.next().map(|c| OpcodeConstant(c as u32)),
            Some('#') => s[1..].parse::<u32>().ok().map(OpcodeConstant),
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

    pub fn to_bytes(&self) -> [u8; 9] {
        fn get_c (c: &OpcodeConstant) -> u32 {
            c.0
        }

        fn get_r (r: &Register) -> u32 {
            match r {
                Register::R1  => 1,
                Register::R2  => 2,
                Register::R3  => 3,
                Register::R4  => 4,
                Register::R5  => 5,
                Register::R6  => 6,
                Register::R7  => 7,
                Register::R8  => 8,
                Register::R9  => 9,
                Register::R10 => 10,
                Register::R11 => 11,
                Register::R12 => 12,
                Register::R13 => 13,
                Register::R14 => 14,
            }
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
            Self::Jlti(rel)       =>   (Opcode::Jlti    as u8,    get_rel(rel), 0),
            Self::Jlta(abs)     =>   (Opcode::Jlta    as u8,      get_abs(abs), 0),
            Self::Jgt(r)        =>   (Opcode::Jgt     as u8,      get_r(r),     0),
            Self::Jgti(rel)     =>   (Opcode::Jgti    as u8,      get_rel(rel), 0),
            Self::Jgta(abs)     =>   (Opcode::Jgta    as u8,      get_abs(abs), 0),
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
            Opcode::Incr => Some(Instruction::Incr(Register::new(arg1)?)),
            Opcode::Addi => Some(Instruction::Addi(Register::new(arg1)?, OpcodeConstant(arg2))),
            Opcode::Addr => Some(Instruction::Addr(Register::new(arg1)?, Register::new(arg2)?)),
            Opcode::Pushr => Some(Instruction::Pushr(Register::new(arg1)?)),
            Opcode::Pushi => Some(Instruction::Pushi(OpcodeConstant(arg1))),
            Opcode::Movi => Some(Instruction::Movi(Register::new(arg1)?, OpcodeConstant(arg2))),
            Opcode::Movr => Some(Instruction::Movr(Register::new(arg1)?, Register::new(arg2)?)),
            Opcode::Movmr => Some(Instruction::Movmr(Register::new(arg1)?, Register::new(arg2)?)),
            Opcode::Movrm => Some(Instruction::Movrm(Register::new(arg1)?, Register::new(arg2)?)),
            Opcode::Movmm => Some(Instruction::Movmm(Register::new(arg1)?, Register::new(arg2)?)),
            Opcode::Printr => Some(Instruction::Printr(Register::new(arg1)?)),
            Opcode::Printm => Some(Instruction::Printm(Register::new(arg1)?)),
            Opcode::Printcr => Some(Instruction::Printcr(Register::new(arg1)?)),
            Opcode::Printcm => Some(Instruction::Printcm(Register::new(arg1)?)),
            Opcode::Jmp => Some(Instruction::Jmp(Register::new(arg1)?)),
            Opcode::Jmpi => Some(Instruction::Jmpi(RelativeAddress(arg1 as i32))),
            Opcode::Jmpa => Some(Instruction::Jmpa(AbsoluteAddress(arg1))),
            Opcode::Cmpi => Some(Instruction::Cmpi(Register::new(arg1)?, OpcodeConstant(arg2))),
            Opcode::Cmpr => Some(Instruction::Cmpr(Register::new(arg1)?, Register::new(arg2)?)),
            Opcode::Jlt => Some(Instruction::Jlt(Register::new(arg1)?)),
            Opcode::Jlti => Some(Instruction::Jlti(RelativeAddress(arg1 as i32))),
            Opcode::Jlta => Some(Instruction::Jlta(AbsoluteAddress(arg1))),
            Opcode::Jgt => Some(Instruction::Jgt(Register::new(arg1)?)),
            Opcode::Jgti => Some(Instruction::Jgti(RelativeAddress(arg1 as i32))),
            Opcode::Jgta => Some(Instruction::Jgta(AbsoluteAddress(arg1))),
            Opcode::Je => Some(Instruction::Je(Register::new(arg1)?)),
            Opcode::Jei => Some(Instruction::Jei(RelativeAddress(arg1 as i32))),
            Opcode::Jea => Some(Instruction::Jea(AbsoluteAddress(arg1))),
            Opcode::Call => Some(Instruction::Call(Register::new(arg1)?)),
            Opcode::Callm => Some(Instruction::Callm(Register::new(arg1)?)),
            Opcode::Ret => Some(Instruction::Ret),
            Opcode::Exit => Some(Instruction::Exit),
            Opcode::Popr => Some(Instruction::Popr(Register::new(arg1)?)),
            Opcode::Popm => Some(Instruction::Popm(Register::new(arg1)?)),
            Opcode::Sleep => Some(Instruction::Sleep(Register::new(arg1)?)),
            Opcode::Input => Some(Instruction::Input(Register::new(arg1)?)),
            Opcode::Inputc => Some(Instruction::Inputc(Register::new(arg1)?)),
            Opcode::SetPriority => Some(Instruction::SetPriority(Register::new(arg1)?)),
            Opcode::SetPriorityI => Some(Instruction::SetPriorityI(OpcodeConstant(arg1))),
        }
    }
}
