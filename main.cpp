#include "midos.hpp"
#include <queue>
#include <string>

int main(int argc, char* argv[]) {

    MidOS os;
    std::queue<std::string> file_queue;

    auto try_load = [&]() {
        while (!file_queue.empty()) {
            if (!os.load_file_into_memory(file_queue.front())) break;
            file_queue.pop();
        }
    };

    if (argc >= 2) {
        for (int i = 1; i < argc; i++)
            file_queue.push(argv[i]);

        try_load();

        while (os.get_process_count() > 0 || !file_queue.empty()) {
            std::string input_line;
            std::getline(std::cin, input_line);
            os.step_process();
            try_load();
            os.print_memory_map();
        }
    }

    return 0;
}
