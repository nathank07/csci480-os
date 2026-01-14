use std::{fs::File, io::{self, BufRead}};

use regex::Regex;

use crate::{cpu::cpu::CPU, instructions::opcode::Instruction, io::input::TestInput, memory::MemoryManager};
use crate::io::{Input, KeyboardInput};

pub struct MidOS {
    cpu: CPU,
    memory: MemoryManager,
    input: Box<dyn Input>,
}

impl MidOS {
    pub fn new(mem_size: usize, stack_limit: usize, heap_limit: usize, global_limit: usize, input: Box<dyn Input>) -> MidOS {
        let mem = MemoryManager::new(mem_size, stack_limit, heap_limit, global_limit);
        MidOS {
            cpu: CPU::new(),
            memory: mem,
            input: input,
        }
    }

    pub fn load_file_into_memory(&mut self, file_path: &str) -> Result<(), String> {
        let file = File::open(file_path).map_err(|e| format!("Failed to open file: {}", e))?;
        let reader = io::BufReader::new(file);
        
        let comment_re = Regex::new(r"^\s*(?:;.*)?$").unwrap();

        for (index, line_result) in reader.lines().enumerate() {
            let line = line_result.map_err(|e| format!("Line {}: Read error: {}", index + 1, e))?;
            
            if comment_re.is_match(&line) {
                continue;
            }

            let instr = Instruction::parse_string(&line)
                .ok_or_else(|| format!("Line {}: Syntax error: '{}'", index + 1, line))?;


            self.memory.write_instr(&instr)
                .map_err(|e| format!("Line {}: Memory Error: {:?}", index + 1, e))?;

        }

        Ok(())
    }

    pub fn dump_memory(&self) {
        println!("{}", self.cpu);
        println!("{}", self.memory);
    }

    pub fn run(&mut self) -> Option<()> {
        self.cpu.execute(&mut self.memory, &mut *self.input).ok()
    }

}