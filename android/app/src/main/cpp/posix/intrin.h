#pragma once
#include <cstdlib>
static inline void __debugbreak() { __builtin_trap(); }
