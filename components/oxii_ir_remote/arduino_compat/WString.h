// components/oxii_ir_remote/arduino_compat/WString.h
#pragma once

#include <string>
#include <algorithm>
#include <cstdlib>

// Arduino String class implementation
class String {
private:
    std::string str;

public:
    String() : str("") {}
    String(const char* cstr) : str(cstr ? cstr : "") {}
    String(const std::string& s) : str(s) {}
    String(int num) : str(std::to_string(num)) {}
    String(unsigned int num) : str(std::to_string(num)) {}
    String(long num) : str(std::to_string(num)) {}
    String(unsigned long num) : str(std::to_string(num)) {}
    String(float num) : str(std::to_string(num)) {}
    String(double num) : str(std::to_string(num)) {}
    
    String(const String& other) : str(other.str) {}
    String& operator=(const String& other) {
        if (this != &other) {
            str = other.str;
        }
        return *this;
    }
    
    size_t length() const { return str.length(); }
    const char* c_str() const { return str.c_str(); }
    void reserve(size_t size) { str.reserve(size); }
    
    String& operator+=(const String& other) {
        str += other.str;
        return *this;
    }
    
    String& operator+=(const char* cstr) {
        if (cstr) str += cstr;
        return *this;
    }
    
    String& operator+=(char c) {
        str += c;
        return *this;
    }
    
    String operator+(const String& other) const {
        return String(str + other.str);
    }
    
    String operator+(const char* cstr) const {
        return String(str + (cstr ? cstr : ""));
    }
    String operator+(char c) const {
        std::string tmp = str;
        tmp += c;
        return String(tmp);
    }
    
    bool operator==(const String& other) const {
        return str == other.str;
    }
    
    bool operator!=(const String& other) const {
        return str != other.str;
    }
    
    char operator[](size_t index) const {
        return (index < str.length()) ? str[index] : 0;
    }
    
    String substring(size_t from) const {
        return String(str.substr(from));
    }
    
    String substring(size_t from, size_t to) const {
        return String(str.substr(from, to - from));
    }
    
    int indexOf(const String& search) const {
        size_t pos = str.find(search.str);
        return (pos != std::string::npos) ? (int)pos : -1;
    }
    
    int indexOf(char c) const {
        size_t pos = str.find(c);
        return (pos != std::string::npos) ? (int)pos : -1;
    }
    
    void replace(const String& search, const String& replace) {
        size_t pos = 0;
        while ((pos = str.find(search.str, pos)) != std::string::npos) {
            str.replace(pos, search.str.length(), replace.str);
            pos += replace.str.length();
        }
    }
    
    void toLowerCase() {
        std::transform(str.begin(), str.end(), str.begin(), ::tolower);
    }
    
    void toUpperCase() {
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);
    }
    
    int toInt() const {
        return std::atoi(str.c_str());
    }
    
    float toFloat() const {
        return std::atof(str.c_str());
    }
};

inline String operator+(char lhs, const String& rhs) {
    String res;
    res.reserve(1 + rhs.length());
    res += lhs;
    res += rhs;
    return res;
}

inline String operator+(const char* lhs, const String& rhs) {
    String res(lhs ? lhs : "");
    res += rhs;
    return res;
}