#pragma once
#include <cstdint>

// MCX.EXE 2.99.7.2601 @ 0x006b4fe0 ?writeTGA8Bit@@YAXPADPAEKK@Z (writeTGA8Bit)
void writeTGA8Bit(const char* fname, const uint8_t* image, uint32_t width, uint32_t height);
// MCX.EXE 2.99.7.2601 @ 0x006b50d0 ?writeTGA@@YAXPADPAEKK@Z (writeTGA)
void writeTGA(const char* fname, const uint8_t* image, uint32_t width, uint32_t height);
// FIX (A): docs/fixes.md (writeTGA8Bit): the screen's colors (256 entries of r, g, b, 0) for the frontend's own screenshots.
extern const uint8_t* shotScreenColors;
