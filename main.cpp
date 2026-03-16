#include "midos.hpp"
#include <iostream>
#include <vector>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <file> [file...]" << std::endl;
        return 1;
    }

    DefaultMidOS os;

    std::vector<std::string> files(argv + 1, argv + argc);
    std::size_t next_file = 0;

    // Load first file to start
    os.load_file_into_memory(files[next_file++]);

    while (next_file < files.size() || os.get_process_count() > 0) {
        // Run a quantum
        os.step_process();

        // Stream in next file if available
        if (next_file < files.size()) {
            os.load_file_into_memory(files[next_file++]);
        }

        os.print_pages_in_use();
    }

    return 0;
}
