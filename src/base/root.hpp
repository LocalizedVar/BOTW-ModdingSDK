#pragma once
// The square root of a number that isn't negative.
#ifdef _MSC_VER
#include <cmath>
#endif

namespace base {

#ifdef _MSC_VER
inline float Root(float v) { return std::sqrt(v); }
#else
inline float Root(float v) { return __builtin_sqrtf(v); }     // one instruction: there is no C library
#endif

}  // namespace base
