#pragma once

#include "cpu.hpp"
#include "memory.hpp"
#include "instructions.hpp"
#include <fstream>
#include <string>
#include <regex>
#include <iostream>

class MidOS {
    CPU cpu;
    MemoryManager memory;
    std::istream& input;

public:

    MidOS(std::istream& input) : cpu{}, memory{}, input{input} {}

    bool load_file_into_memory(const std::string& file_path) {
        std::ifstream file(file_path);
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << file_path << std::endl;
            return false;
        }

        std::regex comment_re(R"(^\s*(?:;.*)?$)");
        std::string line;
        int line_num = 0;

        while (std::getline(file, line)) {
            line_num++;

            if (std::regex_match(line, comment_re)) {
                continue;
            }

            auto instr = Instruction::parse_string(line);
            if (!instr) {
                std::cerr << "Line " << line_num << ": Syntax error: '" << line << "'" << std::endl;
                return false;
            }

            auto bytes = Instruction::to_bytes(*instr);
            auto result = memory.write_instr(bytes);
            if (!result) {
                std::cerr << "Line " << line_num << ": Memory Error" << std::endl;
                return false;
            }
        }

        return true;
    }

    void dump_memory() const {
        std::cout << memory << std::endl;
    }

    bool run() {
        auto result = cpu.execute(memory, input);
        return result.has_value();
    }
};

using DefaultMidOS = MidOS;
