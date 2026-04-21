#include "midos.hpp"
#include <iostream>
#include <queue>
#include <string>
#include <filesystem>
#include <cstdlib>
#include <unistd.h>
#include <fstream>

int main(int argc, char* argv[]) {

    DefaultMidOS os;
    std::queue<std::string> file_queue;

    auto try_load = [&]() {
        while (!file_queue.empty()) {
            if (!os.load_file_into_memory(file_queue.front())) break;
            file_queue.pop();
        }
    };

    // When running ./main <file> ... just try to run everything
    if (argc >= 2) {
        for (int i = 1; i < argc; i++) {
            file_queue.push(argv[i]);
        }

        try_load();

        while (os.get_process_count() > 0 || !file_queue.empty()) {
            os.step_process();
            try_load();
            // os.print_pages_in_use();
        }
    } 
    // Otherwise, use the compiler provided to generate arithmetic statements
    // and run them
    else {
        if (!std::filesystem::exists("./mcc")) {
            std::cerr << "Tried to run compiler binary './mcc' but binary was missing." << std::endl;
            return 1;
        }
        
        char src_tmp[] = "/tmp/mcc_src_XXXXXX";
        char bin_tmp[] = "/tmp/mcc_bin_XXXXXX";
        close(mkstemp(src_tmp));
        close(mkstemp(bin_tmp));

        // change memory size here to see page allocation
        os = MidOS(1 << 31);

        for (;;) {
            std::cout << "> " << std::flush;
            std::string user_input;
            std::getline(std::cin, user_input);

            if (std::cin.eof()) break;

            if (!user_input.empty()) {
                // Write expression to temp source file
                std::ofstream src(src_tmp);
                src << user_input << std::endl;
                src.close();

                // Compile with mcc
                std::string cmd = std::string("./mcc ") + src_tmp + " -o " + bin_tmp;
                std::system(cmd.c_str());

                // Append printr/exit to compiled output
                if (std::filesystem::exists(bin_tmp)) {
                    std::ofstream bin(bin_tmp, std::ios::app);
                    bin << "\nprintr r1\nexit" << std::endl;
                    bin.close();
                }

                if (!os.load_file_into_memory(bin_tmp)) {
                    std::cerr << "Failed to load compiled binary." << std::endl;
                    continue;
                }   
            }

            // Step all loaded processes
            if (os.get_process_count() > 0) {
                os.step_process();
                os.print_pages_in_use();
            }
        }

        std::remove(src_tmp);
        std::remove(bin_tmp);
       
    }

    return 0;
}
