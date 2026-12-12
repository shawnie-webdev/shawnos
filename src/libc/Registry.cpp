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

bool copyText(char* destination, unsigned int capacity, const char* source) {
    if (!destination || !source || capacity == 0)
        return false;

    unsigned int length = 0;
    while (source[length]) {
        if (length + 1 >= capacity)
            return false;
        ++length;
    }

    for (unsigned int i = 0; i < length; ++i)
        destination[i] = source[i];
    destination[length] = '\0';
    return true;
}
}

Registry dreg;

void Registry::initialize() {
    count_ = 0;
}

bool Registry::attach(const Key& key) {
    if (!key.key || key.key[0] == '\0' || count_ >= MAX_KEYS)
        return false;
    if (contains(key.key))
        return false;

    const unsigned int index = count_;
    Key stored = key;

    switch (key.valueType) {
        case RegistryValueType::Integer:
            break;
        case RegistryValueType::String:
            if (!copyText(stringValues_[index], MAX_STRING_LENGTH, key.datachr))
                return false;
            stored.datachr = stringValues_[index];
            break;
        case RegistryValueType::IntegerGetter:
            if (!key.dataintGetter)
                return false;
            break;
        case RegistryValueType::IntegerSetter:
            if (!key.dataintSetter) return false;
            break;
        case RegistryValueType::Command:
            if (!key.command)
                return false;
            break;
        default:
            return false;
    }

    keys_[count_++] = stored;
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

const Key* Registry::at(unsigned int index) const {
    return index < count_ ? &keys_[index] : nullptr;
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
            if (!key->dataintGetter)
                return false;
            *output = key->dataintGetter();
            return true;
        case RegistryValueType::IntegerSetter:
            *output = key->dataint;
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

bool Registry::updateInt(const char* name, int value) {
    Key* key = const_cast<Key*>(lookup(name));
    if (!key || key->type != KeyType::RWKey)
        return false;
    if (key->valueType == RegistryValueType::IntegerSetter) {
        if (!key->dataintSetter || !key->dataintSetter(value)) return false;
        key->dataint = value;
        return true;
    }
    if (key->valueType != RegistryValueType::Integer) return false;
    key->dataint = value;
    return true;
}

bool Registry::updateString(const char* name, const char* value) {
    Key* key = const_cast<Key*>(lookup(name));
    if (!key || key->type != KeyType::RWKey ||
        key->valueType != RegistryValueType::String || !value)
        return false;

    const unsigned int index = static_cast<unsigned int>(key - keys_);
    if (index >= count_ ||
        !copyText(stringValues_[index], MAX_STRING_LENGTH, value))
        return false;

    key->datachr = stringValues_[index];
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

    const int result = key->command(args ? args : "");
    if (output)
        *output = result;
    return true;
}

unsigned int Registry::size() const {
    return count_;
}

unsigned int Registry::capacity() const {
    return MAX_KEYS;
}

}
