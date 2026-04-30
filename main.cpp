#include "midos.hpp"
#include <queue>
#include <string>

int main(int argc, char* argv[]) {

    uint32_t mem_size    = 1 << 15;
    uint8_t  page_bits   = 8;
    uint32_t global_pages = 1;
    uint32_t heap_pages  = 8;
    uint32_t stack_pages = 2;

    std::queue<std::string> file_queue;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if      (arg == "-m"  && i + 1 < argc) mem_size     = std::stoul(argv[++i]);
        else if (arg == "-p"  && i + 1 < argc) page_bits    = std::stoul(argv[++i]);
        else if (arg == "-gp" && i + 1 < argc) global_pages = std::stoul(argv[++i]);
        else if (arg == "-hp" && i + 1 < argc) heap_pages   = std::stoul(argv[++i]);
        else if (arg == "-sp" && i + 1 < argc) stack_pages  = std::stoul(argv[++i]);
        else file_queue.push(arg);
    }

    MidOS os(mem_size, page_bits);

    auto try_load = [&]() {
        std::string input_line;
        std::cout << "File, enter, or Ctrl-D: ";
        std::getline(std::cin, input_line);
        if (input_line != "") file_queue.push(input_line);
        while (!file_queue.empty()) {
            os.load_file_into_memory(file_queue.front(), global_pages, heap_pages, stack_pages);
            file_queue.pop();
        }
    };

    try_load();

    while (os.get_process_count() > 0 || !file_queue.empty()) {
        os.step_process();
        os.print_memory_map();
        try_load();
    }

    std::cout << "\n\nTotal page faults: " << os.page_faults() << "\n";
    std::cout << "Total context switches: " << os.context_switches() << "\n";
    std::cout << "Total quantum consumed: " << os.quantum_consumed_total() << "\n";

    return 0;
}
