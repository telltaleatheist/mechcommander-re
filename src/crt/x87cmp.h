#pragma once
// The x87's float compares (fcom/fcomp, then the status word's C0 and C3), for the ports of the original's branches.
// A NaN on either side sets C0, C2 and C3 together: it is "below" and "equal" at once.

// `test ah, 0x01` after the compare: a is below b, or either is not a number.
inline bool x87Below(double a, double b) { return !(a >= b); }
// `test ah, 0x40`: a equals b, or either is not a number.
inline bool x87Equal(double a, double b) { return !(a < b) && !(a > b); }
