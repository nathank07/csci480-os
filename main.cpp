#include "midos.hpp"
#include <iostream>

int main(int argc, char* argv[]) {
    // if (argc < 2) {
    //     std::cerr << "Usage: " << argv[0] << " <file>" << std::endl;
    //     return 1;
    // }

    DefaultMidOS os;

    std::vector<std::string> program_filepaths = {
        "sample1.midasm",
        "sample2.midasm",
        "sample3.midasm",
        "sample4.midasm",
        "sample5.midasm",
        "sample6.midasm",
        "sample7.midasm",
        "sample8.midasm",
        "sample9.midasm",
        "sample10.midasm",
        "sample11.midasm",
        "sample12.midasm",
    };

    for (auto& program : program_filepaths) {
         if (!os.load_file_into_memory(program)) {
            std::cerr << "Failed to load the input file into memory" << std::endl;
            return 1;
        }
        for (int i = 0; i < 100; i++)
            os.run();
        std::cout << "\n" << program << "just loaded and os ran^\n";
        // os.dump_memory(std::cout);
    }

    
}
