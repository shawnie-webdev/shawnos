#pragma once

#include "datatypes.hpp"
#include <cstdint>

struct Vector2 {
    int x, y;
};

struct Vector3 {
    int x, y, z;
};

struct Vector4 {
    float x, y, z, w;
};

struct Vector2f {
    float x, y;
};

struct Vector3f {
    float x, y, z;
};

struct Vector4f {
    float x, y, z, w;
};

struct Vector2u {
    uint16_t x, y;
};

struct Vector3u {
    uint16_t x, y, z;
};

struct Vector4u {
    uint16_t x, y, z, w;
};
