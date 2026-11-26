#pragma once
#include <stdint.h>
#include <deque>
#include <string>

struct FakeSerial {
    std::deque<char> rx;
    std::string tx;
    int space = 16;
    void begin(unsigned long) {}
    int availableForWrite() { return space; }
    void write(char c) { tx += c; }
    int available() { return rx.size(); }
    int read() { const char c = rx.front(); rx.pop_front(); return c; }
};
extern FakeSerial Serial;
unsigned long micros();
