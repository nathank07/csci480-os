pub trait Input {
    fn read_line(&mut self) -> Option<String>;
    fn read_char(&mut self) -> Option<char>;
}

pub struct KeyboardInput;
pub struct TestInput {
    line: String,
    char: char,
}

impl TestInput {
    pub fn new(testline: &str, testchar: char) -> Self {
        TestInput {
            line: testline.into(),
            char: testchar,
        }
    }
    
}

impl Input for TestInput {
    fn read_line(&mut self) -> Option<String> {
        Some(self.line.clone())
    }

    fn read_char(&mut self) -> Option<char> {
        Some(self.char)
    }
}

impl KeyboardInput {
    pub fn new() -> Self {
        KeyboardInput
    }
}

use std::io::Read;

impl Input for KeyboardInput {
    fn read_line(&mut self) -> Option<String> {
        let mut buf = String::new();
        let handle = std::io::stdin().lock();
        let mut limit = handle.take(64);
        // bring Read into scope to use read_to_string
        limit.read_to_string(&mut buf).ok()?;
        Some(buf)
    }

    fn read_char(&mut self) -> Option<char> {
        let mut buf = [0; 1];
        let mut handle = std::io::stdin().lock();
        if handle.read(&mut buf).ok()? > 0 {
                Some(buf[0] as char)
            } else {
                None
            }
    }
}
