#include "gui/instance.h"

#include <string>

#include "Lib/writefolder.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
namespace {
HANDLE lock = INVALID_HANDLE_VALUE;
}
bool claimSingleInstance() {
  if (lock != INVALID_HANDLE_VALUE) return true;
  const std::string name = inWriteFolder("mcx.lock");
  // No sharing: a second open fails while the first copy holds it; Windows lets go when the process ends.
  lock = CreateFileA(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                     nullptr);
  return lock != INVALID_HANDLE_VALUE;
}
void releaseSingleInstance() {
  if (lock == INVALID_HANDLE_VALUE) return;
  CloseHandle(lock);
  lock = INVALID_HANDLE_VALUE;
}
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
namespace {
int lock = -1;
}
bool claimSingleInstance() {
  if (lock >= 0) return true;
  const std::string name = inWriteFolder("mcx.lock");
  const int fd = open(name.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  if (fd < 0) return false;
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {  // the system lets go when the process ends, however it ends
    close(fd);
    return false;
  }
  lock = fd;
  return true;
}
void releaseSingleInstance() {
  if (lock < 0) return;
  flock(lock, LOCK_UN);
  close(lock);
  lock = -1;
}
#endif
