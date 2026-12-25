#pragma once
#include <stdint.h>
template <class T> static inline T& At(uint32_t a) { return *(T*)(uintptr_t)a; }
