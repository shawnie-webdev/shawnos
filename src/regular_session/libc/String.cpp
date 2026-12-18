#include "String.hpp"

#include <cstdint>

namespace ShawnOS {
namespace {
bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' ||
           c == '\r' || c == '\f' || c == '\v';
}

bool isAlpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

char toLower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}

char toUpper(char c) {
    return c >= 'a' && c <= 'z' ? static_cast<char>(c - ('a' - 'A')) : c;
}

unsigned int textLength(const char* text) {
    if (!text)
        return 0;

    unsigned int length = 0;
    while (text[length])
        ++length;
    return length;
}
}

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

bool String::startsWith(const char* prefix) const {
    if (!prefix)
        return false;

    for (unsigned int i = 0; prefix[i]; ++i) {
        if (i >= length_ || data_[i] != prefix[i])
            return false;
    }
    return true;
}

bool String::endsWith(const char* suffix) const {
    if (!suffix)
        return false;

    const unsigned int suffixLength = textLength(suffix);
    if (suffixLength > length_)
        return false;

    const unsigned int offset = length_ - suffixLength;
    for (unsigned int i = 0; i < suffixLength; ++i) {
        if (data_[offset + i] != suffix[i])
            return false;
    }
    return true;
}

int String::find(const char* text) const {
    if (!text)
        return -1;

    const unsigned int targetLength = textLength(text);
    if (targetLength == 0)
        return 0;
    if (targetLength > length_)
        return -1;

    for (unsigned int i = 0; i <= length_ - targetLength; ++i) {
        unsigned int j = 0;
        while (j < targetLength && data_[i + j] == text[j])
            ++j;
        if (j == targetLength)
            return static_cast<int>(i);
    }
    return -1;
}

bool String::contains(const char* text) const {
    return find(text) >= 0;
}

String String::lower() const {
    String result;
    for (unsigned int i = 0; i < length_; ++i)
        result.push(toLower(data_[i]));
    return result;
}

String String::upper() const {
    String result;
    for (unsigned int i = 0; i < length_; ++i)
        result.push(toUpper(data_[i]));
    return result;
}

String String::capitalize() const {
    String result;
    for (unsigned int i = 0; i < length_; ++i) {
        const char c = i == 0 ? toUpper(data_[i]) : toLower(data_[i]);
        result.push(c);
    }
    return result;
}

String String::title() const {
    String result;
    bool wordStart = true;
    for (unsigned int i = 0; i < length_; ++i) {
        char c = data_[i];
        if (isAlpha(c))
            c = wordStart ? toUpper(c) : toLower(c);
        result.push(c);
        wordStart = isSpace(data_[i]) ||
                    (!isAlpha(data_[i]) && !isDigit(data_[i]) && data_[i] != '_');
    }
    return result;
}

String String::swapcase() const {
    String result;
    for (unsigned int i = 0; i < length_; ++i) {
        char c = data_[i];
        result.push(c >= 'a' && c <= 'z' ? toUpper(c) : toLower(c));
    }
    return result;
}

String String::lstrip() const {
    unsigned int start = 0;
    while (start < length_ && isSpace(data_[start]))
        ++start;
    return substring(start);
}

String String::rstrip() const {
    unsigned int end = length_;
    while (end > 0 && isSpace(data_[end - 1]))
        --end;
    return substring(0, end);
}

String String::strip() const {
    unsigned int start = 0;
    unsigned int end = length_;
    while (start < end && isSpace(data_[start]))
        ++start;
    while (end > start && isSpace(data_[end - 1]))
        --end;
    return substring(start, end - start);
}

String String::trimPrefix(const char* prefix) const {
    if (!prefix || !startsWith(prefix))
        return *this;
    return substring(textLength(prefix));
}

String String::trimSuffix(const char* suffix) const {
    if (!suffix || !endsWith(suffix))
        return *this;
    return substring(0, length_ - textLength(suffix));
}

String String::substring(unsigned int start, unsigned int count) const {
    String result;
    if (start >= length_)
        return result;

    unsigned int end = start + count;
    if (end < start || end > length_)
        end = length_;

    for (unsigned int i = start; i < end; ++i)
        result.push(data_[i]);
    return result;
}

String String::replace(const char* oldText, const char* newText) const {
    if (!oldText || !newText || oldText[0] == '\0')
        return *this;

    String result;
    const unsigned int oldLength = textLength(oldText);
    unsigned int i = 0;

    while (i < length_) {
        bool match = i + oldLength <= length_;
        for (unsigned int j = 0; match && j < oldLength; ++j) {
            if (data_[i + j] != oldText[j])
                match = false;
        }

        if (match) {
            if (!result.append(newText))
                break;
            i += oldLength;
        } else {
            if (!result.push(data_[i]))
                break;
            ++i;
        }
    }
    return result;
}

int String::toInt() const {
    if (length_ == 0)
        return 0;

    bool negative = false;
    unsigned int i = 0;
    if (data_[i] == '-' || data_[i] == '+') {
        negative = data_[i] == '-';
        ++i;
    }
    if (i == length_)
        return 0;

    // Accumulate as unsigned so INT_MIN can be represented safely.
    uint32_t value = 0;
    const uint32_t limit = negative ? 2147483648u : 2147483647u;

    for (; i < length_; ++i) {
        const char c = data_[i];
        if (c < '0' || c > '9')
            return 0;

        const uint32_t digit = static_cast<uint32_t>(c - '0');
        if (value > (limit - digit) / 10u)
            return 0;

        value = value * 10u + digit;
    }

    if (negative) {
        if (value == 2147483648u)
            return (-2147483647 - 1);
        return -static_cast<int>(value);
    }
    return static_cast<int>(value);
}

StringList String::split(const char* separator) const {
    StringList result;
    const unsigned int separatorLength = textLength(separator);

    if (separatorLength == 0) {
        unsigned int i = 0;
        while (i < length_ && result.size() < StringList::MAX_ITEMS) {
            while (i < length_ && isSpace(data_[i]))
                ++i;
            if (i >= length_)
                break;

            String part;
            while (i < length_ && !isSpace(data_[i])) {
                if (!part.push(data_[i])) {
                    // Consume the rest of an overlong token so split always progresses.
                    while (i < length_ && !isSpace(data_[i]))
                        ++i;
                    break;
                }
                ++i;
            }
            result.push(part);
        }
        return result;
    }

    unsigned int start = 0;
    unsigned int i = 0;
    while (i <= length_ && result.size() < StringList::MAX_ITEMS) {
        bool match = i + separatorLength <= length_;
        for (unsigned int j = 0; match && j < separatorLength; ++j) {
            if (data_[i + j] != separator[j])
                match = false;
        }

        if (i == length_ || match) {
            result.push(substring(start, i - start));
            if (i == length_)
                break;
            i += separatorLength;
            start = i;
        } else {
            ++i;
        }
    }
    return result;
}

char String::operator[](unsigned int index) const {
    return index < length_ ? data_[index] : '\0';
}

StringList::StringList() : items_{}, length_(0) {}

bool StringList::push(const String& value) {
    if (length_ >= MAX_ITEMS)
        return false;
    items_[length_++] = value;
    return true;
}

unsigned int StringList::size() const { return length_; }
unsigned int StringList::capacity() const { return MAX_ITEMS; }
bool StringList::empty() const { return length_ == 0; }

void StringList::clear() {
    length_ = 0;
}

const String& StringList::operator[](unsigned int index) const {
    return items_[index < length_ ? index : 0];
}

String& StringList::operator[](unsigned int index) {
    return items_[index < length_ ? index : 0];
}

}

