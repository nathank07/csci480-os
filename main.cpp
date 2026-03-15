#include "midos.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    // if (argc < 2) {
    //     std::cerr << "Usage: " << argv[0] << " <file>" << std::endl;
    //     return 1;
    // }

    DefaultMidOS os;

    // Phase 1: Load short, long, short, long (interleaved sizes)
    // short programs (~9 pages) will finish fast, leaving gaps between long ones
    std::cout << "=== Phase 1: Load interleaved short/long programs ===\n";
    os.load_file_into_memory("midasm/sample1.midasm");   // short (3 instr, 9 pages)
    os.load_file_into_memory("midasm/big_test.midasm");   // long (309 instr, 19 pages)
    os.load_file_into_memory("midasm/sample3.midasm");    // short (5 instr, 9 pages)
    os.load_file_into_memory("midasm/div.midasm");        // long (95 instr, 12 pages)
    os.print_pages_in_use();

    // Phase 2: Run until the short programs die, creating gaps
    std::cout << "=== Phase 2: Run until short programs finish ===\n";
    while (os.step_process()) {
        // sample1 and sample3 finish in 1 quantum (< 16 instructions)
        // so they'll die quickly, leaving 9-page gaps between the long programs
        os.print_pages_in_use();
        if (os.get_process_count() <= 2) break; // stop once short ones are dead
    }

    // Phase 3: Load new programs into the gaps
    // div.midasm needs 12 pages but each gap is only 9 — pages will be scattered
    std::cout << "\n=== Phase 3: Load new programs into gaps ===\n";
    os.load_file_into_memory("midasm/div.midasm");        // 12 pages — won't fit in one 9-page gap, fragments
    os.load_file_into_memory("midasm/sample2.midasm");    // 9 pages — fills remaining space
    os.print_pages_in_use();

    // Phase 4: Run everything to completion
    std::cout << "\n=== Phase 4: Run to completion ===\n";
    os.run();
    
}
