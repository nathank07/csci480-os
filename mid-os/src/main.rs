mod cpu;
mod instructions;
mod memory;
mod io;
mod midos;

use crate::{io::{KeyboardInput, input::TestInput}, midos::MidOS};

fn main() {
    let input = Box::new(KeyboardInput::new());
    let mut os = MidOS::new(128, 32, 32, 64, input);

    match os.load_file_into_memory("../sample12.midasm") {
        Ok(()) => {}
        Err(e) => {
            eprintln!("Failed to load the input file into memory: {}", e);
            return;
        }
    }

    os.run();
    os.dump_memory();

    let mut os2 = MidOS::new(64, 16, 16, 32, Box::new(KeyboardInput::new()));

    match os2.load_file_into_memory("read2.midasm") {
        Ok(()) => {}
        Err(e) => {
            eprintln!("Failed to load the input file into memory: {}", e);
            return;
        }
    }

    //os2.run();
    //os2.dump_memory();
}
