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
    Command
};

using RegistryIntGetter = int (*)();
using RegistryCommand = int (*)(const char* args);

struct Key {
    const char* key;
    KeyType type;
    RegistryValueType valueType;

    union {
        int dataint;
        const char* datachr;
        RegistryIntGetter dataintGetter;
        RegistryCommand command;
    };
};

class Registry {
public:
    static constexpr unsigned int MAX_KEYS = 64;

    Registry();

    void initialize();
    bool attach(const Key& key);

    // Exact, case-sensitive key lookup.
    const Key* lookup(const char* name) const;
    const Key* getKey(const char* name) const;
    bool contains(const char* name) const;

    // Reads either a stored integer or calls its getter each time.
    bool getInt(const char* name, int* output) const;
    bool getString(const char* name, const char** output) const;

    // Executes a registered command and stores its return value.
    bool execute(const char* name, const char* args, int* output) const;

    unsigned int size() const;
    unsigned int capacity() const;

private:
    Key keys_[MAX_KEYS];
    unsigned int count_;
};

}
