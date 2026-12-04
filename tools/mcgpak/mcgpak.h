#pragma once
// mcgpak: lists, unpacks and packs MechCommander Gold's data archives, the FastFiles (.fst) and the packet files
// (.pak), through the port's own readers and writers (src/Lib). README.md says how to use it; the formats are in
// docs/fastfile.md and docs/packetfile.md.
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace mcgpak {

// Everything that goes wrong is one of these, its message in plain words for the person running the tool.
struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

enum class Kind { FastFile, PacketFile };

// The index an unpacked folder keeps: what the archive was, and each entry's name or file and how it was stored.
constexpr const char* kIndexName = "mcgpak-index.txt";

// One entry of an archive, as `list` shows it. A FastFile's has its name; a packet file's its number.
struct Item {
  std::string name;
  uint32_t size = 0;      // unpacked
  uint32_t inArchive = 0; // its bytes in the archive (a packed packet's with its 4-byte size)
  std::string storage;    // "stored", "packed" or "empty"
};

struct Listing {
  Kind kind = Kind::FastFile;
  bool checksum = false;  // a packet file with a checksum in place of its magic
  std::vector<Item> items;
};

// What an archive is: a packet file starts with 0xfeedface (or its checksum, with a .pak name); anything else is
// read as a FastFile. Its header, table and every entry are checked first: an archive that would make the game's
// reader go past it is refused with the reason.
Kind kindOf(const std::filesystem::path& archive);
Listing list(const std::filesystem::path& archive);

// Each entry to a loose file under `folder` (which must be new or empty), and the index. A FastFile's entries go
// under their own paths (data\missions\... as data/missions/...); a packet file's as numbered .bin files.
void unpack(const std::filesystem::path& archive, const std::filesystem::path& folder);

// The folder back into an archive the game reads. With the index: its entries in its order, each stored as it says
// ("auto" packs it when that is smaller), and for a FastFile any file under the folder the index doesn't name added
// after them. With none: every file under the folder, sorted, as a FastFile, or a packet file when `archive` ends
// in .pak. The archive is written beside its place and read back through the port's reader before it takes it; a
// failure leaves no archive.
void pack(const std::filesystem::path& folder, const std::filesystem::path& archive);

}  // namespace mcgpak
