use std::{fs::File, io::{self, BufRead}};

use regex::Regex;

use crate::{cpu::cpu::CPU, instructions::opcode::Instruction, memory::MemoryManager};

pub struct MidOS {
    cpu: CPU,
    memory: MemoryManager,
    current_address: usize,
}

impl MidOS {
    pub fn new(mem_size: usize) -> MidOS {
        MidOS {
            cpu: CPU::new(),
            memory: MemoryManager::new(mem_size),
            current_address: 0,
        }
    }

    pub fn load_file_into_memory(&mut self, file_path: &str) -> Option<()> {
        let file = File::open(file_path).ok()?;
        let reader = io::BufReader::new(file);
        let re = Regex::new(r"^\s*;*\s*$").unwrap();

        for line in reader.lines() {
            let line = line.ok()?;
            if re.is_match(&line) {
                //skip empty lines / comment only lines
                continue;
            }

            Instruction::parse_string(&line)
                .map(|instr| Instruction::get_instruction_as_bytes(&instr))
                .and_then(|bytes| self.memory.write(self.current_address, &bytes).ok())
                .ok_or_else(|| format!("Failed to parse or write instruction: {}", line)).ok()?;

            self.current_address += 9;
        }

        Some(())
    }

    pub fn dump_memory(&self) {
        println!("{}", self.cpu);
        println!("{}", self.memory);
    }

    pub fn run(&mut self) -> Option<()> {
        for i in (0..=self.current_address - 9).step_by(9) {
            let instr_bytes = self.memory.read(i, 9);
            let bytes = match instr_bytes {
                Err(e) => {
                    eprintln!("Error reading instruction {}: {:?}", i, e);
                    return None;
                }
                Ok(bytes) => bytes,
            };
            let instruction = Instruction::from_bytes(bytes.try_into().expect("Slice should be exactly 9 bytes"))?;
            match self.cpu.execute(instruction) {
                Ok(()) => {
                    
                }
                Err(e) => {
                    eprintln!("Error executing instruction at address {}: {}", i, e);
                    return None;
                }
            }
        }

        Some(())
    }

}