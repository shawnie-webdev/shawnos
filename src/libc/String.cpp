#include "String.hpp"

namespace ShawnOS {
String::String() : data_{0}, length_(0) {}

String::String(const char* text) : data_{0}, length_(0) {
    if (text)
        append(text);
}

bool String::push(char value) {
    if (length_ >= MAX_CAPACITY - 1)
        return false;

    data_[length_++] = value;
    data_[length_] = '\0';
    return true;
}

char String::pop() {
    if (length_ == 0)
        return '\0';

    char value = data_[--length_];
    data_[length_] = '\0';
    return value;
}

bool String::append(const char* text) {
    if (!text)
        return false;

    while (*text) {
        if (!push(*text++))
            return false;
    }
    return true;
}

void String::clear() {
    length_ = 0;
    data_[0] = '\0';
}

const char* String::c_str() const { return data_; }
unsigned int String::length() const { return length_; }
unsigned int String::capacity() const { return MAX_CAPACITY; }
bool String::empty() const { return length_ == 0; }

bool String::equals(const char* text) const {
    if (!text)
        return false;

    unsigned int i = 0;
    while (data_[i] && text[i]) {
        if (data_[i] != text[i])
            return false;
        ++i;
    }
    return data_[i] == text[i];
}

char String::operator[](unsigned int index) const {
    return index < length_ ? data_[index] : '\0';
}
}
