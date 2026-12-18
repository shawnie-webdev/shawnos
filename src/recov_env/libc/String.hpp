#pragma once

// Fixed-capacity strings and lists for freestanding code.
// No heap allocation and no dependency on the C++ standard library.
namespace ShawnOS {

class StringList;

class String {
public:
    static constexpr unsigned int MAX_CAPACITY = 256;

    String();
    explicit String(const char* text);

    bool push(char value);
    char pop();
    bool append(const char* text);
    void clear();

    const char* c_str() const;
    unsigned int length() const;
    unsigned int capacity() const;
    bool empty() const;
    bool equals(const char* text) const;

    bool startsWith(const char* prefix) const;
    bool endsWith(const char* suffix) const;
    bool contains(const char* text) const;
    int find(const char* text) const;

    String lower() const;
    String upper() const;
    String capitalize() const;
    String title() const;
    String swapcase() const;

    String lstrip() const;
    String rstrip() const;
    String strip() const;
    String trimPrefix(const char* prefix) const;
    String trimSuffix(const char* suffix) const;
    String substring(unsigned int start, unsigned int count = MAX_CAPACITY) const;
    String replace(const char* oldText, const char* newText) const;
    int toInt() const;

    // A null or empty separator splits on runs of ASCII whitespace.
    // A non-empty separator preserves empty fields, like Python str.split(sep).
    StringList split(const char* separator = nullptr) const;

    char operator[](unsigned int index) const;

private:
    char data_[MAX_CAPACITY];
    unsigned int length_;
};

class StringList {
public:
    static constexpr unsigned int MAX_ITEMS = 32;

    StringList();

    bool push(const String& value);
    unsigned int size() const;
    unsigned int capacity() const;
    bool empty() const;
    void clear();

    const String& operator[](unsigned int index) const;
    String& operator[](unsigned int index);

private:
    String items_[MAX_ITEMS];
    unsigned int length_;
};

}
