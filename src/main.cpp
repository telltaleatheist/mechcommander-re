// main: cLoadString and AssertTest, leaves of the original's L:\mcx\main.cpp (docs/strings.md, docs/errors.md).
#include "main.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "Lib/File.h"
#include "Lib/writefolder.h"

int32_t languageOffset = 0;

// --- cLoadString ---

namespace {

// FIX (A): the exe's string table, as LoadStringA would give it: each id's text in Windows-1252.
std::map<uint32_t, std::string> stringTable;

uint32_t le32(const std::vector<uint8_t>& b, size_t at) {
  return at + 4 <= b.size() ? uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
                                  uint32_t(b[at + 3]) << 24
                            : 0;
}
uint16_t le16(const std::vector<uint8_t>& b, size_t at) {
  return at + 2 <= b.size() ? uint16_t(b[at] | b[at + 1] << 8) : 0;
}

// A UTF-16 unit as Windows-1252 (the code page the game ran under), '?' when it has none.
char toAnsi(uint16_t u) {
  static const uint16_t high[32] = {0x20ac, 0,      0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
                                    0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0,      0x017d, 0,
                                    0,      0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
                                    0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0,      0x017e, 0x0178};
  if (u < 0x80 || (u >= 0xa0 && u <= 0xff)) return char(u);
  for (int i = 0; i < 32; i++)
    if (high[i] == u && u) return char(0x80 + i);
  return '?';
}

}  // namespace

// The resource tree: type 6 (RT_STRING), then each block (id/16 + 1), then its first language; a block holds 16
// strings, each a 16-bit length and that many UTF-16 units.
bool loadStringResources(const char* exePath) {
  std::ifstream in(exePath, std::ios::binary);
  if (!in) return false;
  std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z') return false;
  size_t pe = le32(b, 0x3c);
  if (le32(b, pe) != 0x00004550) return false;
  size_t fileHeader = pe + 4;
  uint16_t numSections = le16(b, fileHeader + 2);
  uint16_t optSize = le16(b, fileHeader + 16);
  size_t opt = fileHeader + 20;
  if (le16(b, opt) != 0x10b) return false;  // PE32
  uint32_t rsrcRva = le32(b, opt + 96 + 2 * 8);
  size_t sections = opt + optSize;
  auto fileAt = [&](uint32_t rva) -> size_t {
    for (uint16_t i = 0; i < numSections; i++) {
      size_t s = sections + 40 * size_t(i);
      uint32_t va = le32(b, s + 12), vsize = le32(b, s + 8), raw = le32(b, s + 20), rawSize = le32(b, s + 16);
      uint32_t span = vsize > rawSize ? vsize : rawSize;
      if (rva >= va && rva < va + span) return raw + (rva - va);
    }
    return 0;
  };
  size_t root = fileAt(rsrcRva);
  if (!rsrcRva || !root) return false;
  auto entries = [&](size_t dir, auto&& each) {
    uint16_t n = uint16_t(le16(b, dir + 12) + le16(b, dir + 14));
    for (uint16_t i = 0; i < n; i++) {
      size_t e = dir + 16 + 8 * size_t(i);
      if (!each(le32(b, e), le32(b, e + 4))) break;
    }
  };
  stringTable.clear();
  entries(root, [&](uint32_t type, uint32_t typeAt) {
    if (type != 6 || !(typeAt & 0x80000000)) return true;
    entries(root + (typeAt & 0x7fffffff), [&](uint32_t block, uint32_t blockAt) {
      if ((block & 0x80000000) || !(blockAt & 0x80000000)) return true;
      entries(root + (blockAt & 0x7fffffff), [&](uint32_t, uint32_t langAt) {
        if (langAt & 0x80000000) return false;
        size_t data = root + langAt;
        size_t at = fileAt(le32(b, data));
        size_t end = at + le32(b, data + 4);
        for (uint32_t i = 0; i < 16 && at + 2 <= end; i++) {
          uint16_t len = le16(b, at);
          at += 2;
          if (len) {
            std::string s;
            for (uint16_t k = 0; k < len && at + 2 <= end; k++, at += 2) s += toAnsi(le16(b, at));
            stringTable[(block - 1) * 16 + i] = s;
          }
        }
        return false;  // the first language
      });
      return true;
    });
    return false;
  });
  return !stringTable.empty();
}

// MCX.EXE 2.99.7.2601 @ 0x0075aa30 ?cLoadString@@YAJPAUHINSTANCE__@@IPADH@Z (cLoadString)
// The buffer cleared, then the string id + languageOffset; the bytes copied (at most bufferSize - 1), 0 for none.
int cLoadString(void* /*instance*/, uint32_t id, char* buffer, int bufferSize) {
  uint32_t uID = id + uint32_t(languageOffset);
  if (bufferSize > 0) std::memset(buffer, 0, size_t(bufferSize));
  // LoadStringA (FIX (A)): the text cut to fit, always ended.
  auto it = stringTable.find(uID & 0xffff);
  if (it == stringTable.end() || bufferSize <= 0) return 0;
  size_t n = it->second.size();
  if (n > size_t(bufferSize - 1)) n = size_t(bufferSize - 1);
  std::memcpy(buffer, it->second.data(), n);
  buffer[n] = 0;
  return int(n);
}

// --- AssertTest ---

AssertState assertState;

namespace {
void noMovies() {}
const char* noSymbol(uint32_t) { return ""; }
uint32_t noAddress() { return 0; }
void noDetails(FixedLengthString&) {}
void reportOnStderr(const char* report, uint32_t) {
  std::fputs(report, stderr);
  std::fputc('\n', stderr);
  assertState.errorReturn = 0;  // quit
}
void nothing() {}
int quitAgain() { return 1; }
void exitNow(int code) { std::_Exit(code); }
}  // namespace

AssertHooks assertHooks = {noMovies,  noSymbol,  noSymbol,  noAddress,      nothing, noAddress, noDetails,
                           noDetails, noDetails, reportOnStderr, nothing, quitAgain, nothing,   exitNow, nothing};

FixedLengthString& FixedLengthString::operator<<(const char* s) {
  if (!s) return *this;
  int32_t n = int32_t(std::strlen(s) + 1);
  if (length + n > size) n = size - length;
  std::memcpy(text + length, s, size_t(n));
  length = length + n - 1;
  text[length] = 0;
  return *this;
}

namespace {
// MCX.EXE 2.99.7.2601 @ 0x0075cb50 ?Hex8Number@@YAPADH@Z (Hex8Number): one shared buffer
const char* hex8Number(uint32_t value) {
  static char text[16];
  std::snprintf(text, sizeof text, "0x%08X", value);
  return text;
}

}  // namespace

// MCX.EXE 2.99.7.2601 @ 0x0075e800 ?AssertTest@@YAHHPAD@Z (AssertTest)
// The report every error, assert and crash makes: default.1st (the symbol, the location and the text, written
// first in case the rest fails), then the report's text, into default.err and the error dialog. The dialog's
// answer: continue (1), ignore (0), or quit, which shuts the game down. An error during a report quits.
int AssertTest(uint32_t flags, const char* text) {
  AssertState& s = assertState;
  if (s.inAssert) {
    if (assertHooks.reentered() == 1) assertHooks.exitGame(1);  // "Unable to continue execution!"
    assertHooks.debugBreak();
    return 0;
  }
  s.errorFlags = flags;
  s.inAssert = true;
  s.exceptionText = text;
  assertHooks.stopMovies();
  // The symbol and location of the address saved last (an exception's), before this report takes its own.
  const char* symbol = assertHooks.symbolFromAddress(s.savedEip);
  const char* location = assertHooks.locationFromAddress(s.savedEip);
  {
    File first;
    first.create(inWriteFolder("default.1st").c_str());  // FIX (A): the write folder, not the game's (docs/fixes.md)
    first.writeLine(symbol);
    first.writeLine(location);
    if (text) first.writeLine(text);
    first.close();
  }
  if (flags & ERR_CAPTURE) s.savedEip = assertHooks.captureAddress();
  assertHooks.initStackWalk();
  assertHooks.walkStack();  // AssertTest's own frame
  if (flags & ERR_WALK_ONCE) s.savedEip = assertHooks.walkStack();
  if (flags & ERR_WALK_TWICE) s.savedEip = assertHooks.walkStack();

  FixedLengthString report{0x2000, 0, new char[0x2000]};
  report.text[0] = 0;
  if (flags & ERR_TITLED) report << s.errorTitle << " : " << text << "\n";
  else s.errorTitle = "ERROR";
  if (flags & ERR_ASSERT) {
    s.errorTitle = "ASSERT";
    report << "ASSERT" << " (" << text << ")\n";
  }
  if (flags & ERR_VERIFY) {
    s.errorTitle = "VERIFY";
    report << "VERIFY" << " (" << text << ")\n";
  }
  if (flags & ERR_EXCEPTION) {
    s.errorTitle = "EXCEPTION";
    report << "EXCEPTION" << " (" << text << ")\n";
  }
  if (flags & ERR_USER_BREAK) {
    s.errorTitle = "USER BREAK";
    report << "USER BREAK" << "\n";
  } else {
    // A one-line summary, built and then thrown away (a log line, once?).
    FixedLengthString summary{0x100, 0, new char[0x100]};
    summary.text[0] = 0;
    if (flags & ERR_EXCEPTION)
      summary << "\n" << location << " : " << s.errorTitle << " : " << text << "'\n\n";
    else
      summary << "\n" << location << " : (" << hex8Number(s.savedEip) << ") - " << s.errorTitle << " : " << text
              << "'\n\n";
    report << "Address  : " << hex8Number(s.savedEip);
    if (symbol && location && *symbol && *location)
      report << "\nLocation : " << symbol << "\nFile     : " << location << "\n\n";
    else
      report << "\nLocation : No .PDB file found\nFile     : No .PDB file found\n\n";
    assertHooks.processorDetails(report);
    delete[] summary.text;
  }
  assertHooks.machineDetails(report);
  assertHooks.gameDetails(report);
  {
    File err;
    err.create(inWriteFolder("default.err").c_str());  // FIX (A), as default.1st
    err.writeLine(report.text);
    err.close();
  }
  s.errorMessage = report.text;
  assertHooks.showDialog(report.text, flags);
  if (s.errorReturn == ERROR_RETURN_CONTINUE) {
    s.inAssert = false;
    s.errorMessage = nullptr;
    delete[] report.text;
    return 1;
  }
  if (s.errorReturn == ERROR_RETURN_IGNORE) {
    assertHooks.hideCursor();
    s.inAssert = false;
    s.errorMessage = nullptr;
    delete[] report.text;
    return 0;
  }
  assertHooks.shutdown();
  assertHooks.exitGame(1);
  delete[] report.text;  // only when exitGame returns (a test's hook)
  s.errorMessage = nullptr;
  s.inAssert = false;
  return 0;
}
