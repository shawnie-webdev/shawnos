#pragma once

#include <stdint.h>

namespace ShawnOS {

enum class KeyType : uint8_t {
    ROKey,
    RWKey
};

enum class RegistryValueType : uint8_t {
    Integer,
    String,
    IntegerGetter,
    IntegerSetter,
    Command
};

using RegistryIntGetter = int (*)();
using RegistryIntSetter = bool (*)(int);
using RegistryCommand = int (*)(const char* args);

struct Key {
    const char* key;
    KeyType type;
    RegistryValueType valueType;

    // Keep the integer payload separate from callback pointers. IntegerSetter
    // keys need both a current value and a persistent setter function.
    int dataint;

    union {
        const char* datachr;
        RegistryIntGetter dataintGetter;
        RegistryIntSetter dataintSetter;
        RegistryCommand command;
    };
};

class Registry {
public:
    static constexpr unsigned int MAX_KEYS = 64;
    static constexpr unsigned int MAX_STRING_LENGTH = 256;

    void initialize();
    bool attach(const Key& key);

    const Key* lookup(const char* name) const;
    const Key* getKey(const char* name) const;
    const Key* at(unsigned int index) const;
    bool contains(const char* name) const;

    bool getInt(const char* name, int* output) const;
    bool getString(const char* name, const char** output) const;
    bool updateInt(const char* name, int value);
    bool updateString(const char* name, const char* value);
    bool load(const char* path = "/etc/registry.cfg");
    bool save(const char* path = "/etc/registry.cfg") const;

    bool execute(const char* name, const char* args, int* output) const;

    unsigned int size() const;
    unsigned int capacity() const;

private:
    Key keys_[MAX_KEYS];
    char stringValues_[MAX_KEYS][MAX_STRING_LENGTH];
    unsigned int count_;
};

// One shared registry used by drivers and shell commands.
extern Registry dreg;

}
