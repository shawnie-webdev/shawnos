#pragma once

enum class KeyType;
struct Key {
    const char* key;
    const KeyType type;
    union {
        int dataint;
        const char* datachr;
    };
};

class Registry {
    struct Key keys[];
public:
    void initialize();
    void attach(Key key);
    const char[[]] lookup(const char* name);
    Key getKey(const char* name);
};