#include "midos.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    // if (argc < 2) {
    //     std::cerr << "Usage: " << argv[0] << " <file>" << std::endl;
    //     return 1;
    // }

    DefaultMidOS os;

    std::vector<std::string> program_filepaths = {
        "div.midasm"
    };

    for (auto& program : program_filepaths) {
         if (!os.load_file_into_memory(program)) {
            std::cerr << "Failed to load the input file into memory" << std::endl;
            return 1;
        }
        // os.dump_memory(std::cout);
    }

    for (int i = 0; i < 10000000; i++) 
        os.run();
    
}
