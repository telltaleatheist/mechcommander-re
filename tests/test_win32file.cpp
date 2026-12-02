#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef __APPLE__
#include <unistd.h>
#endif

#include "Lib/win32file.h"
#include "check.h"

namespace fs = std::filesystem;

namespace {
// A folder that tells case apart: on macOS (whose disks don't) a small case-sensitive disk image, made and
// mounted in the system's temporary folder (an image on another disk may not attach) and removed after; elsewhere
// the test's scratch folder (Linux's disks tell case apart).
struct CaseFolder {
  fs::path path;
  fs::path tmp;
  bool mounted = false;
  CaseFolder() {
#ifdef __APPLE__
    tmp = fs::temp_directory_path() / ("mcg-anycase-" + std::to_string(getpid()));
    fs::create_directories(tmp);
    const fs::path image = tmp / "case.dmg";
    path = tmp / "mount";
    fs::create_directories(path);
    const std::string make = "hdiutil create -quiet -size 8m -fs 'Case-sensitive APFS' -volname mcgcase -ov '" +
                             image.string() + "' && hdiutil attach -quiet -nobrowse -mountpoint '" + path.string() +
                             "' '" + image.string() + "'";
    mounted = std::system(make.c_str()) == 0;
#else
    path = fs::path(MCG_TEST_TMP) / "anycase";
    fs::create_directories(path);
    mounted = true;
#endif
  }
  ~CaseFolder() {
#ifdef __APPLE__
    if (mounted) std::system(("hdiutil detach -quiet -force '" + path.string() + "'").c_str());
    std::error_code ec;
    fs::remove_all(tmp, ec);
#endif
  }
};

std::string readAll(win32::HANDLE h) {
  char buf[64] = {};
  uint32_t got = 0;
  win32::ReadFile(h, buf, sizeof buf - 1, &got);
  return std::string(buf, got);
}
}  // namespace

// Decision 29, FIX (A): the game's names ("data\missions\mission01.fit") are found on a disk that tells case
// apart, whatever case the files have there, as Windows finds them; '\' is a folder's end.
TEST(win32file_any_case) {
  CaseFolder dir;
  EXPECT(dir.mounted);
  if (!dir.mounted) return;
  const fs::path real = dir.path / "Data" / "Missions";
  fs::create_directories(real);
  std::ofstream(real / "Mission01.FIT") << "FITini";
  std::ofstream(dir.path / "readme.TXT") << "top";
  // The folder tells case apart (else this test proves nothing).
  EXPECT(!fs::exists(dir.path / "DATA"));

  const std::string root = dir.path.string();
  EXPECT(win32::diskPath((root + "\\data\\missions\\mission01.fit").c_str()) ==
         (real / "Mission01.FIT").string());
  EXPECT(win32::diskPath((root + "/DATA/MISSIONS/MISSION01.FIT").c_str()) == (real / "Mission01.FIT").string());
  EXPECT(win32::diskPath((root + "/README.txt").c_str()) == (dir.path / "readme.TXT").string());
  // As written when it is there; as given (with '/') when it isn't, in any case.
  EXPECT(win32::diskPath((real / "Mission01.FIT").string().c_str()) == (real / "Mission01.FIT").string());
  EXPECT(win32::diskPath((root + "\\data\\nothing.fit").c_str()) == root + "/data/nothing.fit");
  // ".." and "." along the way.
  std::error_code ec;
  EXPECT(fs::equivalent(win32::diskPath((root + "/data/./MISSIONS/../missions/mission01.fit").c_str()),
                        real / "Mission01.FIT", ec));

  // Opened and read through CreateFileA in any case; a missing one fails with file not found.
  win32::HANDLE h = win32::CreateFileA((root + "\\DATA\\missions\\MISSION01.fit").c_str(), win32::GENERIC_READ,
                                       win32::OPEN_EXISTING);
  EXPECT(h != nullptr);
  if (h) {
    EXPECT(readAll(h) == "FITini");
    win32::CloseHandle(h);
  }
  EXPECT(win32::CreateFileA((root + "\\data\\missions\\none.fit").c_str(), win32::GENERIC_READ,
                            win32::OPEN_EXISTING) == nullptr);
  EXPECT(win32::GetLastError() == win32::ERROR_FILE_NOT_FOUND);
  EXPECT(win32::GetFileAttributesA((root + "\\data\\MISSIONS").c_str()) & win32::FILE_ATTRIBUTE_DIRECTORY);
}
