#pragma once
// lib\aerror: Fatal and Assert, the game's "stop here" (the original's L:\mcx\Lib\aError.cpp). docs/errors.md.
#include <cstdint>

// MCX.EXE 2.99.7.2601 @ 0x00644180 ?Fatal@@YAXIPAD0@Z (Fatal)
void Fatal(uint32_t errorCode, const char* message, const char* message2 = nullptr);
// MCX.EXE 2.99.7.2601 @ 0x00644250 ?Assert@@YAXHIPAD0@Z (Assert)
void Assert(int condition, uint32_t errorCode, const char* message, const char* message2 = nullptr);
