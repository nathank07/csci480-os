#include "midos.hpp"
#include <iostream>
#include <queue>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <file> [file...]" << std::endl;
        return 1;
    }

    DefaultMidOS os;

    std::queue<std::string> file_queue;
    for (int i = 1; i < argc; i++) {
        file_queue.push(argv[i]);
    }

    // Try to load as many queued files as memory allows
    auto try_load = [&]() {
        while (!file_queue.empty()) {
            if (!os.load_file_into_memory(file_queue.front())) break;
            file_queue.pop();
        }
    };

    try_load();

    while (os.get_process_count() > 0 || !file_queue.empty()) {
        os.step_process();
        try_load();
        os.print_pages_in_use();
    }

    return 0;
}
