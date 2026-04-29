#include "midos.hpp"
#include <queue>
#include <string>

int main(int argc, char* argv[]) {

    MidOS os;
    std::queue<std::string> file_queue;

    auto try_load = [&]() {
        std::string input_line;
        std::cout << "File, enter, or Ctrl-D: ";
        std::getline(std::cin, input_line);
        if (input_line != "") file_queue.push(input_line);
        while (!file_queue.empty()) {
            os.load_file_into_memory(file_queue.front());
            file_queue.pop();
        }
    };

    for (int i = 1; i < argc; i++)
        file_queue.push(argv[i]);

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
