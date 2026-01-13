use crate::memory::MemoryManager;

#[derive(Debug)]
pub struct Register(pub u32);
pub struct InstructionPointer(u32);
pub struct ProcessId(u32);
pub struct StackPointer(u32);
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
    registers: [Register; 10],

    register_11: InstructionPointer,
    register_12: ProcessId,
    register_13: StackPointer,
    register_14: GlobalMemoryStart,

    sign_flag: SignFlag,
    zero_flag: ZeroFlag,

    memory: MemoryManager,
}