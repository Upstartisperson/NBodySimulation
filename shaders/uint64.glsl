#version 430 core

struct uint64 {
    uint a
    uint b
}

bool lessThen(uint64 a, uint64 b) {
    return (a.a < b.a) || ((a.a == b.a) && (a.b < b.b));
}

bool isEqual(uint64 a, uint64 b) {
    return (a.a == b.a) && (a.b == b.b)
}