use std::fmt;

use crate::memory;

#[derive(Debug)]
pub enum MemoryError {
    OutOfBounds,
    ReadOnlySegment
}

pub struct MemoryManager {
    memory: Vec<u8>
}

impl MemoryManager {
    pub fn new(size: usize) -> MemoryManager {
        MemoryManager {
            memory: vec![0; size]
        }
    }

    pub fn read(&self, ptr: usize, chunk_size: usize) -> Result<&[u8], MemoryError> {
        self.memory.get(ptr..ptr + chunk_size).ok_or(MemoryError::OutOfBounds)
    }

    pub fn write(&mut self, ptr: usize, chunk: &[u8]) -> Result<(), MemoryError> {
        let end = ptr.checked_add(chunk.len())
            .ok_or(MemoryError::OutOfBounds)?;

        let destination = self.memory.get_mut(ptr..end)
            .ok_or(MemoryError::OutOfBounds)?;

        destination.copy_from_slice(chunk);
        
        Ok(())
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
