#include "../libc/String.hpp"

class VFS {
    public:
    void initalize();
    void attach(mountpoint : ShawnOS::String, filesystem : Filesystem);
};
