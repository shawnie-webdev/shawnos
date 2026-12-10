enum class FSType = {
    "vfs", "fat32", "sysfs", "devfs", "procfs", "vnode"
};

struct Filesystem {
    Type type;          // Variable whose type is the 'Type' enum
    String name;
};