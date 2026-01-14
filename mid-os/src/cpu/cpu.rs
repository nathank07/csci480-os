use core::fmt;

use crate::{instructions::opcode::{Instruction, OpcodeConstant}, memory::MemoryManager};

#[derive(Debug, Copy, Clone)]
pub enum Register {
    R1,  R2,  R3,  R4, R5, 
    R6,  R7,  R8,  R9, R10, 
    R11, R12, R13, R14
}

impl Register {
    pub fn new(val: u32) -> Option<Self> {
        match val {
            1 => Some(Register::R1),
            2 => Some(Register::R2),
            3 => Some(Register::R3),
            4 => Some(Register::R4),
            5 => Some(Register::R5),
            6 => Some(Register::R6),
            7 => Some(Register::R7),
            8 => Some(Register::R8),
            9 => Some(Register::R9),
            10 => Some(Register::R10),
            11 => Some(Register::R11),
            12 => Some(Register::R12),
            13 => Some(Register::R13),
            14 => Some(Register::R14),
            _ => None,
        }
    }
}

pub struct InstructionPointer(u32);
pub struct ProcessId(u32);
pub struct GlobalMemoryStart(u32);
pub struct ClockTicks(u32);

pub enum SignFlag {
    Positive,
    Negative
}

pub enum ZeroFlag {
    Equal,
    NotEqual,
}

pub struct CPU {
    clock: ClockTicks,

    // Addressed 1-10.
    registers: [u32; 10],

    register_11: InstructionPointer,
    register_12: ProcessId,
    sp: u32,
    register_14: GlobalMemoryStart,

    sign_flag: SignFlag,
    zero_flag: ZeroFlag,
}

impl CPU {
    pub fn new() -> Self {
        CPU {
            clock: ClockTicks(0),
            registers: [0; 10],
            register_11: InstructionPointer(0),
            register_12: ProcessId(0),
            sp: 0,
            register_14: GlobalMemoryStart(0),
            sign_flag: SignFlag::Positive,
            zero_flag: ZeroFlag::Equal,
        }
    }

    pub fn execute(&mut self, memory: &mut MemoryManager) -> Result<(), String> {
        let instruction = memory.read_instr(self.register_11.0 as usize).map_err(|e| format!("{:?}", e))?;
        match instruction {
            Instruction::Incr(r) => {self.incr(r); }
            Instruction::Addi(r, OpcodeConstant(value)) => { self.addi(r, value); }
            Instruction::Addr(r1, r2) => { self.addr(r1, r2); }
            Instruction::Pushr(r) => { self.pushr(r, memory); }
            Instruction::Pushi(v) => { self.pushi(v, memory); }
            Instruction::Movi(r, v) => { self.movi(r, v); }
            Instruction::Movr(r1, r2) => { self.movr(r1, r2); }
            Instruction::Printr(r) => { self.printr(r); }
            Instruction::Exit => {
                self.clock.0 += 1;
                return Ok(())
            }
            _ => {
                println!("Unimplemented instruction: {:?}", instruction);
            }
        };
        self.clock.0 += 1;
        self.register_11.0 += 9;
        self.execute(memory)
    }

    fn access_register(&mut self, register: Register) -> &mut u32 {
        match register {
            Register::R1 => &mut self.registers[0],
            Register::R2 => &mut self.registers[1],
            Register::R3 => &mut self.registers[2],
            Register::R4 => &mut self.registers[3],
            Register::R5 => &mut self.registers[4],
            Register::R6 => &mut self.registers[5],
            Register::R7 => &mut self.registers[6],
            Register::R8 => &mut self.registers[7],
            Register::R9 => &mut self.registers[8],
            Register::R10 => &mut self.registers[9],
            Register::R11 => &mut self.register_11.0,
            Register::R12 => &mut self.register_12.0,
            Register::R13 => &mut self.sp,
            Register::R14 => &mut self.register_14.0,   
        }
    }

    fn incr(&mut self, r: Register) {
        let reg = self.access_register(r);
        *reg = reg.wrapping_add(1);
    }

    fn addi(&mut self, r: Register, value: u32) {
        let reg = self.access_register(r);
        *reg = reg.wrapping_add(value);
    }
    
    fn addr(&mut self, r1: Register, r2: Register) {
        let reg2 = *self.access_register(r2);
        let reg1 = self.access_register(r1);
        *reg1 = reg1.wrapping_add(reg2);
    }

    fn pushr(&mut self, r: Register, memory: &mut MemoryManager) {
        let reg = *self.access_register(r);
        self.sp = self.sp.wrapping_sub(4);
        memory.push_stack(reg);
    }

    fn pushi(&mut self, v: OpcodeConstant, memory: &mut MemoryManager) {
        self.sp = self.sp.wrapping_sub(4);
        memory.push_stack(v.0);
    }

    fn movi(&mut self, r: Register, v: OpcodeConstant) {
        let reg = self.access_register(r);
        *reg = v.0;
    }

    fn movr(&mut self, r1: Register, r2: Register) {
        let val = *self.access_register(r2);
        let reg1 = self.access_register(r1);
        *reg1 = val;
    }

    fn movmr(&mut self, r1: Register, r2: Register) {

    }

    fn movrm(&mut self, r1: Register, r2: Register) {

    }

    fn movmm(&mut self, r1: Register, r2: Register) {

    }

    fn printr(&mut self, r: Register) {
        let val = *self.access_register(r);
        println!("{}", val);
    }
}

impl fmt::Display for CPU {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        writeln!(f, "\nticks: {}", self.clock.0)?;

        // Collect registers 1..=14 into a vector for printing.
        let mut regs: Vec<u32> = Vec::with_capacity(14);
        // registers 1..=10 are in the array
        for r in &self.registers {
            regs.push(*r);
        }
        regs.push(self.register_11.0);
        regs.push(self.register_12.0);
        regs.push(self.sp);
        regs.push(self.register_14.0);

        let cols = 7;
        for row in 0..2 {
            let mut line = String::new();
            for col in 0..cols {
                let idx = row * cols + col; 
                if idx >= regs.len() { break; }
                let reg_num = idx + 1;
                let val = regs[idx];
                let cell = format!("r{:<2}: {:#010x}", reg_num, val);
                if col > 0 {
                    line.push_str("  ");
                }
                line.push_str(&cell);
            }
            writeln!(f, "{}", line)?;
        }

        Ok(())
    }
}
