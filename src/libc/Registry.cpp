#include "Registry.hpp"

namespace ShawnOS {

namespace {
bool textEquals(const char* left, const char* right) {
    if (!left || !right)
        return false;

    unsigned int i = 0;
    while (left[i] && right[i]) {
        if (left[i] != right[i])
            return false;
        ++i;
    }

    return left[i] == right[i];
}
}

Registry::Registry() : keys_{}, count_(0) {}

void Registry::initialize() {
    count_ = 0;
}

bool Registry::attach(const Key& key) {
    if (!key.key || key.key[0] == '\0' || count_ >= MAX_KEYS)
        return false;

    // A name may only be registered once. This prevents ambiguous lookups.
    if (contains(key.key))
        return false;

    switch (key.valueType) {
        case RegistryValueType::Integer:
            break;
        case RegistryValueType::String:
            if (!key.datachr)
                return false;
            break;
        case RegistryValueType::IntegerGetter:
            if (!key.dataintGetter)
                return false;
            break;
        case RegistryValueType::Command:
            if (!key.command)
                return false;
            break;
        default:
            return false;
    }

    keys_[count_++] = key;
    return true;
}

const Key* Registry::lookup(const char* name) const {
    if (!name || name[0] == '\0')
        return nullptr;

    for (unsigned int i = 0; i < count_; ++i) {
        if (textEquals(keys_[i].key, name))
            return &keys_[i];
    }

    return nullptr;
}

const Key* Registry::getKey(const char* name) const {
    return lookup(name);
}

bool Registry::contains(const char* name) const {
    return lookup(name) != nullptr;
}

bool Registry::getInt(const char* name, int* output) const {
    if (!output)
        return false;

    const Key* key = lookup(name);
    if (!key)
        return false;

    switch (key->valueType) {
        case RegistryValueType::Integer:
            *output = key->dataint;
            return true;

        case RegistryValueType::IntegerGetter:
            *output = key->dataintGetter();
            return true;

        default:
            return false;
    }
}

bool Registry::getString(const char* name, const char** output) const {
    if (!output)
        return false;

    const Key* key = lookup(name);
    if (!key || key->valueType != RegistryValueType::String)
        return false;

    *output = key->datachr;
    return true;
}

bool Registry::execute(
    const char* name,
    const char* args,
    int* output
) const {
    const Key* key = lookup(name);
    if (!key || key->valueType != RegistryValueType::Command ||
        !key->command)
        return false;

    if (output)
        *output = key->command(args ? args : "");
    else
        key->command(args ? args : "");

    return true;
}

unsigned int Registry::size() const {
    return count_;
}

unsigned int Registry::capacity() const {
    return MAX_KEYS;
}

}
