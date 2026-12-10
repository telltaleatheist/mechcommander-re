#pragma once
// The original's L:\mcx\main.cpp (docs/fixes.md, mainwin).
#include <cstdint>

#include "main.h"
#include "win32stub.h"

extern winstub::EXCEPTION_RECORD SavedExceptRec;  // 0x0080a880
extern winstub::CONTEXT SavedContext;             // 0x0080a8d0

// MCX.EXE 2.99.7.2601 @ 0x0075aa70 ?ReadRegistry@@YAPADPAD0@Z (ReadRegistry)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
char* ReadRegistry(const char* key, const char* value);
// MCX.EXE 2.99.7.2601 @ 0x0075b970 ?GetMapiError@@YAPADH@Z (GetMapiError)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* GetMapiError(int32_t code);
// MCX.EXE 2.99.7.2601 @ 0x0075bac0 ?SendMail@@YAPADPAUHWND__@@PAD111@Z (SendMail)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* SendMail(winstub::HWND window, const char* subject, const char* text, const char* screenImage,
                     const char* logFile);
// MCX.EXE 2.99.7.2601 @ 0x0075bbe0 ?LoadImageHlp@@YA_NXZ (LoadImageHlp)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
bool LoadImageHlp();
// MCX.EXE 2.99.7.2601 @ 0x0075bd10 ?ReadMemory@@YGHPAXPBX0KPAK@Z (ReadMemory)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
int32_t ReadMemory(void* process, const void* base, void* buffer, uint32_t size, uint32_t* read);
// MCX.EXE 2.99.7.2601 @ 0x0075bd60 ?InitStackWalk@@YAXXZ (InitStackWalk)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
void InitStackWalk();
// MCX.EXE 2.99.7.2601 @ 0x0075bdb0 ?WalkStack@@YAHXZ (WalkStack)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
int32_t WalkStack();
// MCX.EXE 2.99.7.2601 @ 0x0075bdf0 ?GetLocationFromAddress@@YAPADH@Z (GetLocationFromAddress)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* GetLocationFromAddress(int32_t address);
// MCX.EXE 2.99.7.2601 @ 0x0075be70 ?GetSymbolFromAddress@@YAPADH@Z (GetSymbolFromAddress)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* GetSymbolFromAddress(int32_t address);
// MCX.EXE 2.99.7.2601 @ 0x0075bf40 ?InitImageHlp@@YAXXZ (InitImageHlp)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
void InitImageHlp();
// MCX.EXE 2.99.7.2601 @ 0x0075c040 ?DestroyImageHlp@@YAXXZ (DestroyImageHlp)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
void DestroyImageHlp();
// MCX.EXE 2.99.7.2601 @ 0x0075e5c0 ?GetBugNotes@@YAPADPAUHWND__@@@Z (GetBugNotes)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
char* GetBugNotes(winstub::HWND dialog);
// MCX.EXE 2.99.7.2601 @ 0x0075f610 ?_exception_code@@YAPADPAU_EXCEPTION_RECORD@@@Z (_exception_code)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* ExceptionCode(winstub::EXCEPTION_RECORD* record);
// MCX.EXE 2.99.7.2601 @ 0x0075f680 ?ProcessException@@YGJPAU_EXCEPTION_POINTERS@@@Z (ProcessException)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
int32_t ProcessException(winstub::EXCEPTION_POINTERS* pointers);
// MCX.EXE 2.99.7.2601 @ 0x0075dc60 ?GetProcessorDetails@@YAXAAVFixedLengthString@@@Z (GetProcessorDetails)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
void GetProcessorDetails(FixedLengthString& out);
// MCX.EXE 2.99.7.2601 @ 0x0075d080 ?FindDLL@@YAPADPAD@Z (FindDLL)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* FindDLL(const char* name);
// MCX.EXE 2.99.7.2601 @ 0x0075d330 ?GetDLLInfo@@YAPADPAD@Z (GetDLLInfo)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
const char* GetDLLInfo(const char* name);
// MCX.EXE 2.99.7.2601 @ 0x0075d420 ?GetDLLVersions@@YAXAAVFixedLengthString@@@Z (GetDLLVersions)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
void GetDLLVersions(FixedLengthString& out);
// MCX.EXE 2.99.7.2601 @ 0x0075aad0 ?ScanCards@@YAXAAVFixedLengthString@@@Z (ScanCards)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
void ScanCards(FixedLengthString& out);
// MCX.EXE 2.99.7.2601 @ 0x0075c070 ?ErrorDialogProc@@YGHPAUHWND__@@IIJ@Z (ErrorDialogProc)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
int WINSTUB_STDCALL ErrorDialogProc(winstub::HWND dialog, winstub::UINT message, winstub::WPARAM wParam,
                                    winstub::LPARAM lParam);
// MCX.EXE 2.99.7.2601 @ 0x0075e600 ?GrabScreenImage@@YAPADXZ (GrabScreenImage)
// FIX (A): never called; preserved (docs/fixes.md, mainwin).
char* GrabScreenImage();
