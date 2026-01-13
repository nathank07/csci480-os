mod cpu;
mod instructions;
mod memory;

use crate::instructions::opcode::Instruction;

use std::fs::File;
use std::io::{BufRead, BufReader};

fn main() {
    let file = File::open("longinput.midasm").expect("Failed to open file");
    let reader = BufReader::new(file);
    for line in reader.lines() {
        let line = line.expect("Failed to read line");
        match Instruction::parse_string(&line) {
            Some(instr) => {
                let bytes = Instruction::get_instruction_as_bytes(&instr);
            },
            None => {
                println!("Failed to parse instruction: {}", line);
            }
        };
    }
}
