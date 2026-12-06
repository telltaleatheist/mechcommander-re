#pragma once

inline bool x87Below(double a, double b) { return !(a >= b); }
inline bool x87Equal(double a, double b) { return !(a < b) && !(a > b); }
