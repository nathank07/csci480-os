use core::fmt;
use std::cmp::Ordering;

use crate::{instructions::opcode::{AbsoluteAddress, Instruction, OpcodeConstant, RelativeAddress}, io::Input, memory::{MemoryManager, memorymanager::MemoryError}};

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
pub struct StackPointer(u32);
pub struct ProcessId(u32);
pub struct GlobalMemoryStart(u32);
pub struct ClockTicks(u32);

pub enum SleepState {
    Cycles(u32),
    Indefinite,
    Disabled
}

#[derive(PartialEq, Eq)]
pub enum SignFlag {
    Positive,
    Negative,
    Zero
}

#[allow(dead_code)] // wrapped MemoryError field is propagated via map_err
pub enum CPUError {
    MemoryError(MemoryError),
    CharEncodingError
}

pub struct CPU {
    clock: ClockTicks,
    sleep: SleepState,

    // Addressed 1-10.
    registers: [u32; 10],

    ip: InstructionPointer,
    pid: ProcessId,
    sp: StackPointer,
    memstart: GlobalMemoryStart,

    sign_flag: bool,
    zero_flag: bool,
}

impl CPU {
    pub fn new() -> Self {
        CPU {
            clock: ClockTicks(0),
            sleep: SleepState::Disabled,
            registers: [0; 10],
            ip: InstructionPointer(0),
            pid: ProcessId(0),
            sp: StackPointer(0),
            memstart: GlobalMemoryStart(0),
            sign_flag: true,
            zero_flag: false,
        }
    }

    pub fn execute(&mut self, memory: &mut MemoryManager, input: &mut dyn Input) -> Result<(), CPUError> {
        loop {
            match self.sleep {
                SleepState::Disabled => {},
                SleepState::Indefinite => {
                    return Ok(());
                },
                SleepState::Cycles(cycles) => {
                    if cycles == 0 {
                        self.sleep = SleepState::Disabled;
                    } else {
                        self.sleep = SleepState::Cycles(cycles - 1);
                        self.clock.0 = self.clock.0.wrapping_add(1);
                        continue;
                    }
                },
            }

            let instruction = memory.read_instr(self.ip.0 as usize).map_err(CPUError::MemoryError)?;
            
            match instruction {
                Instruction::Incr(r) => {self.incr(r); }
                Instruction::Addi(r, v) => { self.addi(r, v); }
                Instruction::Addr(r1, r2) => { self.addr(r1, r2); }
                Instruction::Pushr(r) => { self.pushr(r, memory)?; }
                Instruction::Pushi(v) => { self.pushi(v, memory)?; }
                Instruction::Movi(r, v) => { self.movi(r, v); }
                Instruction::Movr(r1, r2) => { self.movr(r1, r2); }
                Instruction::Movmr(r1, r2) => { self.movmr(r1, r2, memory)?; }
                Instruction::Movrm(r1, r2) => { self.movrm(r1, r2, memory)?; }
                Instruction::Movmm(r1, r2) => { self.movmm(r1, r2, memory)?; }
                Instruction::Printr(r) => { self.printr(r); }
                Instruction::Printm(r) => { let _ = self.printm(r, memory); }
                Instruction::Printcr(r) => { let _ = self.printcr(r); }
                Instruction::Printcm(r) => { let _ = self.printcm(r, memory); }
                Instruction::Cmpi(r, v) => { self.cmpi(r, v); }
                Instruction::Cmpr(r1, r2) => { self.cmpr(r1, r2); }
                Instruction::Sleep(r) => { self.sleep(r); }
                Instruction::Input(r) => { self.input(r, input); }
                Instruction::Inputc(r) => { self.inputc(r, input); }
                Instruction::Popr(r) => { self.popr(r, memory)?; }
                Instruction::Popm(r) => { self.popm(r, memory)?; }
                Instruction::SetPriority(r) => { self.set_priority(r, memory); }
                Instruction::SetPriorityI(c) => { self.set_priority_imm(c, memory); }
                // ** Jump/IP instructions - avoids pushing ip ** //
                Instruction::Jmp(r) => { 
                    self.jmp(r);                        
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Jmpi(r) => { 
                    self.jmpi(r);                       
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                } 
                Instruction::Jmpa(a) => { 
                    self.jmpa(a);                       
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                } 
                Instruction::Jlt(r) =>  { 
                    self.jmpif(r, SignFlag::Negative);  
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                } 
                Instruction::Jlti(a) => { 
                    self.jmpifi(a, SignFlag::Negative); 
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Jlta(a) => { 
                    self.jmpifa(a, SignFlag::Negative); 
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Jgt(r) =>  { 
                    self.jmpif(r, SignFlag::Positive);  
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Jgti(a) => { 
                    self.jmpifi(a, SignFlag::Positive); 
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                } 
                Instruction::Jgta(a) => { 
                    self.jmpifa(a, SignFlag::Positive); 
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                } 
                Instruction::Je(r) => { 
                    self.jmpif(r, SignFlag::Zero);      
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Jei(a) => { 
                    self.jmpifi(a, SignFlag::Zero);     
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Jea(a) => { 
                    self.jmpifa(a, SignFlag::Zero);     
                    self.clock.0 = self.clock.0.wrapping_add(1); 
                    continue;  
                }
                Instruction::Call(r) => { 
                    self.call(r, memory)?;
                    self.clock.0 = self.clock.0.wrapping_add(1);
                    continue;
                }
                Instruction::Callm(r) => { 
                    self.callm(r, memory)?; 
                    self.clock.0 = self.clock.0.wrapping_add(1);
                    continue;
                }
                Instruction::Ret => { 
                    self.ret(memory)?; 
                    self.clock.0 = self.clock.0.wrapping_add(1);
                    continue;
                }
                // ** End Jump/IP Instructions ** //
                Instruction::Exit => {
                    self.clock.0 = self.clock.0.wrapping_add(1);
                    return Ok(())
                }
                
            };
            self.clock.0 = self.clock.0.wrapping_add(1);
            self.ip.0 += 9;
        }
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
            Register::R11 => &mut self.ip.0,
            Register::R12 => &mut self.pid.0,
            Register::R13 => &mut self.sp.0,
            Register::R14 => &mut self.memstart.0,
        }
    }

    fn read_register(&self, register: Register) -> &u32 {
        match register {
            Register::R1 => &self.registers[0],
            Register::R2 => &self.registers[1],
            Register::R3 => &self.registers[2],
            Register::R4 => &self.registers[3],
            Register::R5 => &self.registers[4],
            Register::R6 => &self.registers[5],
            Register::R7 => &self.registers[6],
            Register::R8 => &self.registers[7],
            Register::R9 => &self.registers[8],
            Register::R10 => &self.registers[9],
            Register::R11 => &self.ip.0,
            Register::R12 => &self.pid.0,
            Register::R13 => &self.sp.0,
            Register::R14 => &self.memstart.0,
        }
    }

    fn set_flag_state(&mut self, state: SignFlag) {
        match state {
            SignFlag::Negative => {
                self.sign_flag = true;
                self.zero_flag = false;
            },
            SignFlag::Zero => {
                self.sign_flag = false;
                self.zero_flag = true;
            },
            SignFlag::Positive => {
                self.sign_flag = false;
                self.zero_flag = false;
            },
        }
    }

    fn get_flag_state(&self) -> SignFlag {
        match (self.sign_flag, self.zero_flag) {
            (true, false) => SignFlag::Negative,
            (false, true) => SignFlag::Zero,
            _ =>             SignFlag::Positive,
        }
    }

    // todo: implement negative registers
    fn get_reg_address(&self, r: Register) -> AbsoluteAddress {
        AbsoluteAddress(*self.read_register(r) as u32)
    }

    fn get_absolute_address(&self, address: RelativeAddress) -> AbsoluteAddress {
        AbsoluteAddress(address.0 as u32 + self.ip.0)
    }

    fn incr(&mut self, r: Register) {
        let reg = self.access_register(r);
        *reg = reg.wrapping_add(1);
    }

    fn addi(&mut self, r: Register, value: OpcodeConstant) {
        let reg = self.access_register(r);
        *reg = reg.wrapping_add(value.0);
    }
    
    fn addr(&mut self, r1: Register, r2: Register) {
        let reg2 = *self.read_register(r2);
        let reg1 = self.access_register(r1);
        *reg1 = reg1.wrapping_add(reg2);
    }

    fn pushr(&mut self, r: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        let val = *self.read_register(r);
        memory.push_stack(val)
              .and_then(|_| { self.sp.0 = self.sp.0.wrapping_sub(4); Ok(()) })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn pushi(&mut self, v: OpcodeConstant, memory: &mut MemoryManager) -> Result<(), CPUError> {
        memory.push_stack(v.0)
              .and_then(|_| { self.sp.0 = self.sp.0.wrapping_sub(4); Ok(()) })
              .map_err(|e| CPUError::MemoryError(e))
        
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

    fn movmr(&mut self, r1: Register, r2: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        memory.read_raw(*self.read_register(r2) as usize, 32)
            .and_then(|bytes| {
                let reg1 = self.access_register(r1);
                *reg1 = u32::from_le_bytes(bytes[..4].try_into().unwrap());
                Ok(())
            })
            .map_err(|e| CPUError::MemoryError(e))
    }

    fn movrm(&mut self, r1: Register, r2: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        let r1addr = *self.read_register(r1);
        memory.write_raw(r1addr as usize, &self.read_register(r2).to_le_bytes())
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn movmm(&mut self, r1: Register, r2: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        let src_addr = *self.read_register(r2) as usize;
        let dst_addr = *self.read_register(r1) as usize;

        let bytes = memory.read_raw(src_addr, 32)
                          .map_err(|e| CPUError::MemoryError(e))?
                          .to_vec();
        
        memory.write_raw(dst_addr, &bytes)
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn printr(&self, r: Register) {
        let val = *self.read_register(r);
        println!("{}", val);
    }

    fn printm(&self, r: Register, memory: &MemoryManager) -> Result<(), CPUError> {
        let addr = *self.read_register(r);
        memory.read_raw(addr as usize, 9)
              .and_then(|val| {
                  for byte in val {
                      print!("{:02x}", byte);
                  }
                  Ok(())
              })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn printcm(&self, r: Register, memory: &MemoryManager) -> Result<(), CPUError> {
        let addr = *self.read_register(r);
        memory.read_raw(addr as usize, 1)
              .and_then(|val| {
                  for byte in val {
                      print!("{:02x}", byte);
                  }
                  Ok(())
              })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn printcr(&self, r: Register) -> Result<(), CPUError> {
        let val = *self.read_register(r);
        char::from_u32(val)
             .ok_or(CPUError::CharEncodingError)
             .and_then(|char| {
                print!("{}", char);
                Ok(())
             })
    }

    fn jmp(&mut self, r: Register) {
        let addr = self.get_reg_address(r);
        self.jmpa(addr);
    }

    fn jmpi(&mut self, address: RelativeAddress) {
        let addr = self.get_absolute_address(address).0;
        self.jmpa(AbsoluteAddress(addr));
    }

    fn jmpa(&mut self, address: AbsoluteAddress) {
        self.ip.0 = address.0;
    }


    fn cmpi(&mut self, r: Register, value: OpcodeConstant) {
        let reg_val = self.read_register(r);

        let flag = match reg_val.cmp(&value.0) {
            Ordering::Less    => SignFlag::Negative,
            Ordering::Equal   => SignFlag::Zero,
            Ordering::Greater => SignFlag::Positive,
        };

        self.set_flag_state(flag);

        let reg = self.access_register(r);
        *reg = reg.wrapping_sub(value.0);
    }

    fn cmpr(&mut self, r1: Register, r2: Register) {
        let val2 = self.read_register(r2);
        self.cmpi(r1, OpcodeConstant(*val2));
    }

    fn jmpif(&mut self, r: Register, if_flag_eq: SignFlag) {
        let abs = self.get_reg_address(r);
        self.jmpifa(abs, if_flag_eq);
    }

    fn jmpifi(&mut self, address: RelativeAddress, if_flag_eq: SignFlag) {
        let abs = self.get_absolute_address(address);
        self.jmpifa(abs, if_flag_eq);
    }

    fn jmpifa(&mut self, address: AbsoluteAddress, if_flag_eq: SignFlag) {
        if if_flag_eq != self.get_flag_state() {
            return;
        }
        self.jmpa(address);
    }

    fn call(&mut self, r: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        let ret_addr = self.ip.0 + 9;
        memory.push_stack(ret_addr)
              .and_then(|_| {
                  let reg = *self.read_register(r);
                  self.ip.0 += reg;
                  Ok(())
              })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn callm(&mut self, r: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        let ret_addr = self.ip.0 + 9;
        memory.push_stack(ret_addr)
              .and_then(|_| {
                  let src_addr = *self.read_register(r) as usize;
                  let bytes = memory.read_raw(src_addr, 32)?;
                  let value = u32::from_le_bytes(bytes[..4].try_into().unwrap());
                  self.ip.0 += value;
                  Ok(())
              })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn ret(&mut self, memory: &mut MemoryManager) -> Result<(), CPUError> {
        memory.pop_stack()
              .and_then(|ret_addr| { self.ip.0 = ret_addr; Ok(())})
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn popr(&mut self, r: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        memory.pop_stack()
              .and_then(|value| {
                  let reg = self.access_register(r);
                  *reg = value;
                  Ok(())
              })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn popm(&mut self, r: Register, memory: &mut MemoryManager) -> Result<(), CPUError> {
        memory.pop_stack()
              .and_then(|value| {
                  let reg = self.access_register(r);
                  memory.write_raw(*reg as usize, &value.to_le_bytes())?;
                  Ok(())
              })
              .map_err(|e| CPUError::MemoryError(e))
    }

    fn sleep(&mut self, r: Register) {
        let cycles = *self.read_register(r);
        if cycles == 0 {
            self.sleep = SleepState::Indefinite;
        } else {
            self.sleep = SleepState::Cycles(cycles);
        }   
    }

    fn input(&mut self, r: Register, i: &mut dyn Input) {
        if let Some(line) = i.read_line() {
            let reg = self.access_register(r);
            let bytes = line.as_bytes();
            let mut value: u32 = 0;
            for (i, &b) in bytes.iter().take(4).enumerate() {
                value |= (b as u32) << (8 * i);
            }
            *reg = value;
        }
    }

    fn inputc(&mut self, r: Register, i: &mut dyn Input) {
        if let Some(c) = i.read_char() {
            let reg = self.access_register(r);
            *reg = c as u32;
        }
    }

    fn set_priority(&mut self, r: Register, memory: &mut MemoryManager) {

    }

    fn set_priority_imm(&mut self, priority: OpcodeConstant, memory: &mut MemoryManager) {

    }
}

impl fmt::Display for CPU {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        writeln!(f, "\nticks: {}", self.clock.0)?;

        let mut regs: Vec<u32> = Vec::with_capacity(14);

        for r in &self.registers {
            regs.push(*r);
        }
        regs.push(self.ip.0);
        regs.push(self.pid.0);
        regs.push(self.sp.0);
        regs.push(self.memstart.0);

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
