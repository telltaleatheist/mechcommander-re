#pragma once
// Engine/Writegif.cpp: the screenshot writers (docs/pictures.md). Despite the file's name, both write TGA.
#include <cstdint>

// MCX.EXE 2.99.7.2601 @ 0x006b4fe0 ?writeTGA8Bit@@YAXPADPAEKK@Z (writeTGA8Bit)
void writeTGA8Bit(const char* fname, const uint8_t* image, uint32_t width, uint32_t height);
// MCX.EXE 2.99.7.2601 @ 0x006b50d0 ?writeTGA@@YAXPADPAEKK@Z (writeTGA)
void writeTGA(const char* fname, const uint8_t* image, uint32_t width, uint32_t height);
