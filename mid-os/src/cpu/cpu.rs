use core::fmt;

use crate::instructions::opcode::Instruction;

#[derive(Debug, Copy, Clone)]
pub struct Register(pub u32);

impl Register {
    pub fn new(val: u32) -> Option<Self> {
        if val <= 14 {
            Some(Register(val))
        } else {
            None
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

    pub fn execute(&mut self, instruction: Instruction) -> Result<(), String> {
        match instruction {
            Instruction::Incr(Register(r)) => {
                self.increment(r)
            }
            _ => {
                println!("Unimplemented instruction: {:?}", instruction);
                Ok(())
            }
        }?;
        self.clock.0 += 1;
        Ok(())
    }

    fn access_register(&mut self, reg_index: u32) -> Option<&mut u32> {
        match reg_index {
            1..=10 => Some(&mut self.registers[(reg_index as usize) - 1]),
            _ => None
        }
    }

    fn increment(&mut self, r: u32) -> Result<(), String> {
        let reg = self.access_register(r);
        match reg {
            None => return Err(format!("Invalid register index: {}", r)),
            Some(reg) => {
                *reg += 1;
                Ok(())

            }
        }        
    }
}

impl fmt::Display for CPU {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        writeln!(f, "CPU Info:")?;
        writeln!(f, "ticks: {}\n", self.clock.0)?;

        // Collect registers 1..=14 into a vector for printing.
        let mut regs: Vec<u32> = Vec::with_capacity(14);
        // registers 1..=10 are in the array
        for r in &self.registers {
            regs.push(*r);
        }
        // 11: instruction pointer
        regs.push(self.register_11.0);
        // 12: process id
        regs.push(self.register_12.0);
        // 13: stack pointer (sp)
        regs.push(self.sp);
        // 14: global memory start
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
