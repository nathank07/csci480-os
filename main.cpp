#include "midos.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <file>" << std::endl;
        return 1;
    }

    DefaultMidOS os(std::cin);

    if (!os.load_file_into_memory(argv[1])) {
        std::cerr << "Failed to load the input file into memory" << std::endl;
        return 1;
    }

    os.run();
    // os.dump_memory();
}
