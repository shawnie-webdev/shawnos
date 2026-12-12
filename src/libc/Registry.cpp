#include "String.hpp"
// note this is not the regular cpp string class

using namespace ShawnOS;

enum class KeyType {
    ROKey,
    RWKey
};

struct Key {
    const char* key;
    const KeyType type;
    union {
        int dataint;
        const char* datachr;
    };
};

class Registry {
    struct Key keys[]; //runtime will fill this up

public:
    void attach(Key key) {
        Key keys.append(key);
    }

    const char[[]] lookup(const char* name) {
        const char[[]] matches;
        // list of const char[], hopefully

        for (unsigned int i = 0; i < keys.size(); i++) {
            String keyname;
            keyname.append(keys[i].key);

            String keyword;
            keyword.append(name);
            if (keyname.contains(keyword.c_str())) {
                matches.append(keyname.c_str());
            }
        }

        return matches;
    }

    Key getkey(const char* name) {
        for (unsigned int i = 0; i < keys.size(); i++) {
            String keyname;
            keyname.append(keys[i].key);

            String keyword;
            keyword.append(name);
            if (keyname.contains(keyword.c_str())) {
                return keys[i];
            }
        }
    }
};