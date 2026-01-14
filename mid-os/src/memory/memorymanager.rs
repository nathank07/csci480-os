use std::fmt;

use crate::{instructions::opcode::Instruction, memory};

#[derive(Debug)]
pub enum MemoryError {
    OutOfBounds,
    ReadOnlySegment,
    NoInstructionFound,
    StackOverflow,
    StackUnderflow
}

pub struct MemoryManager {
    memory: Vec<u8>,
    code: usize,
    global: usize,
    heap: usize,
    stack: usize,
    stack_limit: usize,
    heap_limit: usize,
    global_limit: usize
}

impl MemoryManager {
    pub fn new(size: usize, stack_limit: usize, heap_limit: usize, global_limit: usize) -> MemoryManager {
        MemoryManager {
            memory: vec![0; size],
            code: 0,
            global: 0,
            heap: 0,
            stack: size - 4,
            stack_limit: size - stack_limit,
            heap_limit: heap_limit,
            global_limit: global_limit
        }
    }

    pub fn read_raw(&self, ptr: usize, chunk_size: usize) -> Result<&[u8], MemoryError> {
        self.memory.get(ptr..ptr + chunk_size).ok_or(MemoryError::OutOfBounds)
    }

    pub fn write_raw(&mut self, ptr: usize, chunk: &[u8]) -> Result<(), MemoryError> {
        let end = ptr.checked_add(chunk.len())
            .ok_or(MemoryError::OutOfBounds)?;

        let destination = self.memory.get_mut(ptr..end)
            .ok_or(MemoryError::OutOfBounds)?;

        destination.copy_from_slice(chunk);
        
        Ok(())
    }

    pub fn read_instr(&self, ptr: usize) -> Result<Instruction, MemoryError> {
        let bytes = self.read_raw(ptr, 9)?;

        let bytes_array: [u8; 9] = bytes.try_into().map_err(|_| MemoryError::OutOfBounds)?;

        let instruction = Instruction::from_bytes(bytes_array).ok_or(MemoryError::NoInstructionFound)?;
        
        Ok(instruction)
    }

    pub fn write_instr(&mut self, instr: &Instruction) -> Result<(), MemoryError> {
        let bytes = Instruction::to_bytes(instr);
        let ptr = self.code;
        self.code += 9;
        self.write_raw(ptr, &bytes)
    }
    
    pub fn write_instr_ptr(&mut self, instr: &Instruction, ptr: usize) -> Result<(), MemoryError> {
        let bytes = Instruction::to_bytes(instr);
        self.write_raw(ptr, &bytes)
    }
    
    pub fn push_stack(&mut self, value: u32) -> Result<(), MemoryError> {
        self.stack -= 4;

        if self.stack < self.code + self.global + self.heap || self.stack < self.stack_limit {
            return Err(MemoryError::StackOverflow);
        }
        
        let bytes = value.to_le_bytes();
        self.write_raw(self.stack, &bytes)
    }

    pub fn pop_stack(&mut self) -> Result<u32, MemoryError> {
        let bytes = self.read_raw(self.stack, 4)?;
        let value = u32::from_le_bytes(bytes.try_into().map_err(|_| MemoryError::StackUnderflow)?);
        self.stack += 4;
        Ok(value)
    }
}

impl fmt::Display for MemoryManager {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        for (i, byte) in self.memory.iter().enumerate() {
            if i > 0 && i % 9 == 0 {
                writeln!(f)?;
            }
            write!(f, "{:02x} ", byte)?;
        }
        Ok(())
    }
}
