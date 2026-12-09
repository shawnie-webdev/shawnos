#pragma once

// Fixed-capacity string for freestanding code.
// No heap allocation and no dependency on the C++ standard library.
namespace ShawnOS {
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

    char operator[](unsigned int index) const;

private:
    char data_[MAX_CAPACITY];
    unsigned int length_;
};
}
