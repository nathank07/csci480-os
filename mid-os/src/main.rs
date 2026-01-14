mod cpu;
mod instructions;
mod memory;
mod midos;

use crate::midos::{MidOS};

fn main() {
    let mut os = MidOS::new(64);

    match os.load_file_into_memory("input.midasm") {
        Some(()) => {}
        None => {
            eprintln!("Failed to load the input file into memory.");
            return;
        }
    }

    os.dump_memory();
    os.run();
    os.dump_memory();
}
