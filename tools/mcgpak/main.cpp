// mcgpak: the command line (README.md).
#include <cstdio>
#include <cstring>
#include <string>

#include "mcgpak.h"

namespace {

const char* kUsage =
    "mcgpak: MechCommander Gold's archives, FastFiles (.fst) and packet files (.pak)\n"
    "\n"
    "  mcgpak list <archive>             what is in it: each entry, its size, how it is stored\n"
    "  mcgpak unpack <archive> <folder>  every entry to a loose file in a new or empty folder\n"
    "  mcgpak pack <folder> <archive>    the folder back into an archive the game reads\n"
    "\n"
    "The game reads a loose file in its folder before an archive's copy, so a mod can ship\n"
    "only the files it changes. README.md says more.\n";

int list(const char* archive) {
  const mcgpak::Listing l = mcgpak::list(archive);
  const bool fast = l.kind == mcgpak::Kind::FastFile;
  std::printf("%s, %zu %s%s\n", fast ? "FastFile" : "packet file", l.items.size(), fast ? "entries" : "packets",
              l.checksum ? " (with a checksum)" : "");
  std::printf("%12s %12s  %-7s %s\n", "size", "in archive", "stored", fast ? "name" : "packet");
  for (const mcgpak::Item& i : l.items)
    std::printf("%12u %12u  %-7s %s\n", i.size, i.inArchive, i.storage.c_str(), i.name.c_str());
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const std::string cmd = argc > 1 ? argv[1] : "";
  try {
    if (cmd == "list" && argc == 3) return list(argv[2]);
    if (cmd == "unpack" && argc == 4) {
      mcgpak::unpack(argv[2], argv[3]);
      std::printf("unpacked %s into %s\n", argv[2], argv[3]);
      return 0;
    }
    if (cmd == "pack" && argc == 4) {
      mcgpak::pack(argv[2], argv[3]);
      std::printf("packed %s into %s (read back: the same)\n", argv[2], argv[3]);
      return 0;
    }
  } catch (const mcgpak::Error& e) {
    std::fprintf(stderr, "mcgpak: %s\n", e.what());
    return 1;
  } catch (const std::bad_alloc&) {
    std::fprintf(stderr, "mcgpak: not enough memory\n");
    return 1;
  }
  const bool help = cmd == "help" || cmd == "-h" || cmd == "--help";
  std::fputs(kUsage, help ? stdout : stderr);
  return help ? 0 : 2;
}
