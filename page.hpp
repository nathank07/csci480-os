#include <cstdint>

struct Page {
    uint32_t pid;
    // is_valid not needed because it's handled by the memory class
    bool is_dirty = false;
};