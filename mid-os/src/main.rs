mod cpu;
mod instructions;
mod memory;
mod midos;

use crate::midos::{MidOS};

fn main() {
    let mut os = MidOS::new(512, 128, 128, 256);

    match os.load_file_into_memory("input.midasm") {
        Ok(()) => {}
        Err(e) => {
            eprintln!("Failed to load the input file into memory: {}", e);
            return;
        }
    }

    os.dump_memory();
    os.run();
    os.dump_memory();
}
