#pragma once

#include "cpu.hpp"
#include "memory.hpp"
#include "pcb.hpp"
#include "instructions.hpp"
#include <algorithm>
#include <fstream>
#include <string>
#include <regex>
#include <iostream>
#include <ranges>

class MidOS {
    std::vector<uint8_t> memory;
    std::vector<bool> pages_in_use;
    std::vector<PCB> programs;
    std::istream& input;

public:

    MidOS(std::istream& input, uint32_t mem_size = 65536)
        : memory(mem_size, 0)
        , pages_in_use(mem_size / 256, false)
        , input{input} {}

    bool load_file_into_memory(const std::string& file_path) {
        std::ifstream file(file_path);
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << file_path << std::endl;
            return false;
        }

        std::regex comment_re(R"(^\s*(?:;.*)?$)");
        std::string line;
        int line_num = 0;

        std::vector<std::array<uint8_t, 9>> instructions;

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

            instructions.push_back(Instruction::to_bytes(*instr));
        }

        uint32_t code_size = instructions.size() * 9;
        uint32_t code_pages = (code_size + 255) / 256;
        uint32_t global_pages = 16;
        uint32_t stack_pages = 16;
        uint32_t heap_pages = 32;
        uint32_t pages_required = code_pages + global_pages + stack_pages + heap_pages;

        auto free_indices = std::views::iota(0u, (uint32_t)pages_in_use.size())
            | std::views::filter([&](uint32_t i) { return !pages_in_use[i]; })
            | std::views::take(pages_required)
            | std::views::transform([](uint32_t i) { return i * 256; });

        std::vector<uint32_t> pages;
        std::ranges::copy(free_indices, std::back_inserter(pages));

        if (pages.size() < pages_required) {
            std::cerr << "Out of memory loading " << file_path << std::endl;
            return false;
        }

        for (auto addr : free_indices) {
            pages_in_use[addr / 256] = true;
        }

        MemoryManager mmu(memory, pages);

        for (auto& bytes : instructions) {
            auto result = mmu.write_instr(bytes);
            if (!result) {
                std::cerr << "Memory Error loading " << file_path << std::endl;
                return false;
            }
        }

        programs.emplace_back(std::move(mmu));

        return true;
    }

    void dump_memory() const {
        // std::cout << mmu << std::endl;
    }

    bool run() {
        // auto result = cpu.execute(mmu, input);
        // return result.has_value();
    }
};

using DefaultMidOS = MidOS;
