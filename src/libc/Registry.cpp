#include "String.hpp"
#include "Registry.hpp"
// note this is not the regular cpp string class

using namespace ShawnOS;

enum class KeyType {
    ROKey,
    RWKey
};

void Registry::attach(Key key) {
        Key keys.append(key);
    }

    const char[[]] Registry::lookup(const char* name) {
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

    Key Registry::getKey(const char* name) {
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