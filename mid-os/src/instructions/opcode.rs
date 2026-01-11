pub struct Register(pub u8);

pub struct AbsoluteAddress(pub u32);
pub struct RelativeAddress(pub i32);

pub enum OpcodeConstant {
    Number(u32),
    Letter(u32)
}



//  OP            ARG1              ARG2
enum Instruction {
    Incr         (Register), 
    Addi         (Register,         OpcodeConstant),
    Addr         (Register,         Register),
    Pushr        (Register),
    Pushi        (OpcodeConstant),
    Movi         (Register,         Register),
    Movmr        (Register,         Register),
    Movrm        (Register,         Register),
    Movmm        (Register,         Register),
    Printr       (Register),
    Printm       (Register),
    Printcr      (Register),
    Printcm      (Register),
    Jmp          (Register),
    Jmpi         (RelativeAddress),
    Jmpa         (AbsoluteAddress),
    Cmpi         (Register,         OpcodeConstant),
    Cmpr         (Register,         Register),
    Jlt          (Register),
    Jlti         (OpcodeConstant),
    Jlta         (AbsoluteAddress),
    Jgt          (Register),
    Jgti         (RelativeAddress),
    Jgta         (RelativeAddress),
    Je           (Register),
    Jei          (RelativeAddress),
    Jea          (AbsoluteAddress),
    Call         (Register),
    Callm        (Register),
    Ret,
    Exit,
    Popr         (Register),
    Popm         (Register),
    Sleep        (Register),
    Input        (Register),
    Inputc       (Register),
    SetPriority  (Register),
    SetPriorityI (OpcodeConstant)
}

impl Instruction {
    pub fn calculate_jump_target(&self, current_ip: u32) -> u32 {
        match self {
            Instruction::Jmpa(addr) => addr.0,
            Instruction::Jmpi(offset) => {
                (current_ip as i32 + offset.0) as u32
            },
            _ => current_ip
        }
    }
}