#include "midos.hpp"
#include <iostream>

int main() {
    DefaultMidOS os(std::cin);

    if (!os.load_file_into_memory("mid-os/read.midasm")) {
        std::cerr << "Failed to load the input file into memory" << std::endl;
        return 1;
    }

    os.run();
    // os.dump_memory();
}
