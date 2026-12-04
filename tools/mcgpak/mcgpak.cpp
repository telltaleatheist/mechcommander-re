// mcgpak: MechCommander Gold's archives through the port's readers and writers (mcgpak.h, README.md).
#include "mcgpak.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "Lib/Packet.h"
#include "Lib/ffile.h"
#include "Lib/lzcomp.h"

namespace fs = std::filesystem;

namespace mcgpak {
namespace {

constexpr uint32_t kEntrySize = sizeof(FastFileEntry);  // 262
constexpr uint32_t kNameRoom = sizeof(FastFileEntry::name);  // 250, the end zero included
constexpr uint32_t kMaxUnpacked = 256u << 20;  // an entry or packet this tool will unpack (the disc's largest: 6 MB)
constexpr uint32_t kMaxPacketFile = 0x1fffffff;  // a packet's offset is 29 bits

std::string show(const fs::path& p) { return p.filename().string(); }

uint32_t u32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void put32(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 0; i < 4; i++) out.push_back(uint8_t(v >> (8 * i)));
}

uintmax_t lengthOf(const fs::path& p) {
  std::error_code ec;
  if (!fs::is_regular_file(p, ec)) throw Error(p.string() + ": no such file");
  uintmax_t n = fs::file_size(p, ec);
  if (ec) throw Error(p.string() + ": can't read it (" + ec.message() + ")");
  return n;
}

// `n` bytes from `at` (all of them there, or an error).
std::vector<uint8_t> readAt(const fs::path& p, uintmax_t at, uintmax_t n) {
  std::ifstream in(p, std::ios::binary);
  std::vector<uint8_t> out(static_cast<size_t>(n));
  if (in) in.seekg(std::streamoff(at));
  if (!in || !in.read(reinterpret_cast<char*>(out.data()), std::streamsize(n)))
    throw Error(p.string() + ": can't read it");
  return out;
}

void writeAll(const fs::path& p, const std::vector<uint8_t>& bytes) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  if (!out || !out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size())) || !out.flush())
    throw Error(p.string() + ": can't write it");
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c + 0x20);
  return s;
}

std::string number(uint64_t n) {
  std::string s = std::to_string(n);
  for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
  return s;
}

// ---- FastFiles: a count, 262-byte entries (offset, size in the archive, size unpacked, a 250-byte name), the bytes.

struct FastEntry {
  uint32_t offset = 0, size = 0, realSize = 0;
  std::string name;
  bool packed() const { return size != realSize; }
};

// The table, every entry checked against the archive's length: FastFile::open trusts the count, and readFast the
// offsets and sizes.
std::vector<FastEntry> fastTable(const fs::path& a) {
  const uintmax_t len = lengthOf(a);
  if (len < 4) throw Error(show(a) + ": too short to be a FastFile (" + std::to_string(len) + " bytes)");
  if (len > 0x7fffffff) throw Error(show(a) + ": larger than a FastFile can be (2 GB)");
  const uint32_t count = u32(readAt(a, 0, 4).data());
  const uint64_t tableEnd = 4 + uint64_t(count) * kEntrySize;
  if (count > 0x7fffffff || tableEnd > len)
    throw Error(show(a) + ": not a FastFile: its count (" + number(count) + ") needs a table of " + number(tableEnd) +
                " bytes, and it has " + number(len));
  const std::vector<uint8_t> table = readAt(a, 4, tableEnd - 4);
  std::vector<FastEntry> out(count);
  for (uint32_t i = 0; i < count; i++) {
    const uint8_t* e = table.data() + size_t(i) * kEntrySize;
    FastEntry& f = out[i];
    f.offset = u32(e), f.size = u32(e + 4), f.realSize = u32(e + 8);
    const char* name = reinterpret_cast<const char*>(e + 12);
    const void* end = std::memchr(name, 0, kNameRoom);
    const std::string what = show(a) + ": entry " + std::to_string(i);
    if (!end) throw Error(what + ": its name doesn't end within its 250 bytes");
    f.name.assign(name, static_cast<const char*>(end));
    if (f.name.empty()) throw Error(what + " has no name");
    const std::string named = what + " (" + f.name + ")";
    if (f.offset > 0x7fffffff || f.size > 0x7fffffff || f.realSize > 0x7fffffff)
      throw Error(named + ": a negative offset or size");
    if (f.offset < tableEnd) throw Error(named + ": its bytes start inside the table");
    if (uint64_t(f.offset) + f.size > len)
      throw Error(named + ": its " + number(f.size) + " bytes at " + number(f.offset) + " run past the archive's end (" +
                  number(len) + " bytes)");
    if (f.packed() && f.realSize > kMaxUnpacked)
      throw Error(named + ": it says it unpacks to " + number(f.realSize) + " bytes, more than this tool unpacks");
  }
  return out;
}

// The archive through the port's FastFile (lib\ffile.cpp), as the game reads it: each entry's bytes, unpacked.
class FastReader {
 public:
  explicit FastReader(const fs::path& a) : path_(a), table_(fastTable(a)) {
    const int32_t r = ff_.open(a.string().c_str());
    if (r != 0) throw Error(show(a) + ": the game's reader can't open it (error " + std::to_string(r) + ")");
    if (uint32_t(ff_.numFiles) != table_.size()) throw Error(show(a) + ": changed while it was read");
  }
  ~FastReader() { ff_.close(); }  // (which frees the table too)
  FastReader(const FastReader&) = delete;
  FastReader& operator=(const FastReader&) = delete;

  const std::vector<FastEntry>& table() const { return table_; }
  std::vector<uint8_t> read(uint32_t i) {
    const FastEntry& e = table_[i];
    std::vector<uint8_t> buf(std::max<uint32_t>(e.realSize, 1));
    ff_.files[i].inUse = 1;  // (openFast by name would find the first of two the same)
    ff_.files[i].position = 0;
    const int32_t n = ff_.readFast(int32_t(i), buf.data(), int32_t(e.realSize));
    ff_.files[i].inUse = 0;
    if (n != int32_t(e.realSize))
      throw Error(show(path_) + ": entry " + std::to_string(i) + " (" + e.name + "): " +
                  (e.packed() ? "its packed bytes don't unpack to the " + number(e.realSize) + " bytes its table says"
                              : "can't read it"));
    buf.resize(e.realSize);
    return buf;
  }

 private:
  fs::path path_;
  std::vector<FastEntry> table_;
  FastFile ff_;
};

// ---- Packet files: 0xfeedface (or a checksum), the table's end, the table (29-bit offset, 3-bit type), packets.

struct PacketEntry {
  uint32_t type = 0, offset = 0, end = 0, unpacked = 0;
};

const char* storageName(uint32_t type) { return type == STORAGE_RAW ? "stored" : type == STORAGE_LZD ? "packed" : "empty"; }

// The table, every entry checked: seekPacket takes each packet's size from where the next starts, and readPacket
// trusts it and a packed packet's own size.
std::vector<PacketEntry> packetTable(const fs::path& a, bool* checksum) {
  const uintmax_t len = lengthOf(a);
  if (len < 12) throw Error(show(a) + ": too short to be a packet file (" + std::to_string(len) + " bytes)");
  if (len > kMaxPacketFile) throw Error(show(a) + ": larger than a packet file can be (512 MB)");
  const std::vector<uint8_t> head = readAt(a, 0, 8);
  const uint32_t first = u32(head.data()), tableEnd = u32(head.data() + 4);
  *checksum = first != PACKET_MAGIC;
  if (*checksum) {
    std::ifstream in(a, std::ios::binary);
    in.seekg(4);
    uint32_t sum = 0;
    char chunk[65536];
    while (in.read(chunk, sizeof chunk) || in.gcount() > 0) {
      for (std::streamsize i = 0; i < in.gcount(); i++) sum += uint8_t(chunk[i]);
      if (in.eof()) break;
    }
    if (sum != first) {
      char text[128];
      std::snprintf(text, sizeof text, ": not a packet file: it starts with 0x%08x, neither 0xfeedface nor its checksum",
                    first);
      throw Error(show(a) + text);
    }
  }
  if (tableEnd < 8 || tableEnd % 4 != 0 || tableEnd > len)
    throw Error(show(a) + ": not a packet file: its table's end (" + number(tableEnd) + ") isn't a place in it");
  const uint32_t count = tableEnd / 4 - 2;
  const std::vector<uint8_t> table = readAt(a, 8, uint64_t(count) * 4);
  std::vector<PacketEntry> out(count);
  for (uint32_t i = 0; i < count; i++) {
    PacketEntry& p = out[i];
    const uint32_t e = u32(table.data() + 4 * size_t(i));
    p.type = e >> 29, p.offset = e & 0x1fffffff;
    p.end = i + 1 == count ? uint32_t(len) : u32(table.data() + 4 * size_t(i + 1)) & 0x1fffffff;
    const std::string what = show(a) + ": packet " + std::to_string(i);
    if (p.type != STORAGE_RAW && p.type != STORAGE_LZD && p.type != STORAGE_NULL)
      throw Error(what + ": storage type " + std::to_string(p.type) + ", which the game's reader refuses");
    if (p.offset < tableEnd) throw Error(what + ": it starts inside the table");
    if (p.end > len) throw Error(what + ": it runs past the file's end (the next packet starts past it)");
    if (p.end < p.offset)
      throw Error(what + ": it ends (where the next starts, " + number(p.end) + ") before it starts (" +
                  number(p.offset) + ")");
    if (p.type == STORAGE_RAW) p.unpacked = p.end - p.offset;
    if (p.type == STORAGE_LZD) {
      if (p.end - p.offset < 4) throw Error(what + ": packed, but too short to hold its size");
      p.unpacked = u32(readAt(a, p.offset, 4).data());
      if (p.unpacked > kMaxUnpacked)
        throw Error(what + ": it says it unpacks to " + number(p.unpacked) + " bytes, more than this tool unpacks");
    }
  }
  return out;
}

// The file through the port's PacketFile (lib\Packet.cpp), as the game reads it.
class PacketReader {
 public:
  explicit PacketReader(const fs::path& a) : path_(a), table_(packetTable(a, &checksum_)) {
    const int32_t r = pf_.open(a.string().c_str());
    if (r != 0) throw Error(show(a) + ": the game's reader can't open it (error " + std::to_string(r) + ")");
    if (uint32_t(pf_.getNumPackets()) != table_.size()) throw Error(show(a) + ": changed while it was read");
  }
  PacketReader(const PacketReader&) = delete;
  PacketReader& operator=(const PacketReader&) = delete;

  bool checksum() const { return checksum_; }
  const std::vector<PacketEntry>& table() const { return table_; }
  std::vector<uint8_t> read(uint32_t i) {
    const PacketEntry& e = table_[i];
    if (e.type == STORAGE_NULL) return {};
    std::vector<uint8_t> buf(std::max<uint32_t>(e.unpacked, 1));
    const int32_t n = pf_.readPacket(int32_t(i), buf.data());
    if (n != int32_t(e.unpacked))
      throw Error(show(path_) + ": packet " + std::to_string(i) + ": " +
                  (e.type == STORAGE_LZD ? "its packed bytes don't unpack to the " + number(e.unpacked) +
                                               " bytes its size says"
                                         : "can't read it"));
    buf.resize(e.unpacked);
    return buf;
  }

 private:
  fs::path path_;
  bool checksum_ = false;
  std::vector<PacketEntry> table_;
  PacketFile pf_;
};

// ---- Folders and the index.

// An entry's name as a path under the folder: its parts split at \ or /, none empty, "." or "..", or naming a drive
// or holding a character Windows refuses in a file name (an archive can't write outside the folder).
fs::path entryPath(const std::string& name) {
  fs::path out;
  std::string part;
  auto add = [&] {
    if (part.empty() || part == "." || part == ".." || part.find_first_of(":<>\"|?*") != std::string::npos)
      throw Error("the entry named \"" + name + "\" can't be a file under the folder");
    out /= part;
    part.clear();
  };
  for (char c : name) {
    if (c == '\\' || c == '/') add();
    else if (uint8_t(c) < 0x20) throw Error("the entry named \"" + name + "\" has a control character in its name");
    else part += c;
  }
  add();
  return out;
}

// A file's path under the folder as an entry's name: its parts joined with \, as the game asks for them.
std::string entryName(const fs::path& rel) {
  std::string out;
  for (const fs::path& part : rel) {
    if (!out.empty()) out += '\\';
    out += part.string();
  }
  return out;
}

// The folder unpack writes into, new or empty; what it wrote is taken away again unless done() is called (an archive
// found damaged halfway leaves nothing).
class OutFolder {
 public:
  explicit OutFolder(const fs::path& folder) : folder_(folder) {
    std::error_code ec;
    if (fs::exists(folder, ec)) {
      if (!fs::is_directory(folder, ec)) throw Error(folder.string() + ": not a folder");
      if (!fs::is_empty(folder, ec)) throw Error(folder.string() + ": not empty (unpack into a new or empty folder)");
    } else {
      made_ = true;
    }
    fs::create_directories(folder, ec);
    if (ec) throw Error(folder.string() + ": can't make it (" + ec.message() + ")");
  }
  ~OutFolder() {
    if (done_) return;
    std::error_code ec;
    if (made_) fs::remove_all(folder_, ec);
    else
      for (const auto& d : fs::directory_iterator(folder_, ec)) fs::remove_all(d.path(), ec);
  }
  OutFolder(const OutFolder&) = delete;
  OutFolder& operator=(const OutFolder&) = delete;
  void done() { done_ = true; }

 private:
  fs::path folder_;
  bool made_ = false, done_ = false;
};

struct IndexLine {
  std::string storage;  // stored, packed, auto, empty
  std::string name;     // a FastFile entry's name, or a packet's file
};

struct Index {
  Kind kind = Kind::FastFile;
  bool checksum = false;
  std::vector<IndexLine> lines;
};

Index readIndex(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) throw Error(file.string() + ": can't read it");
  Index index;
  std::string line;
  int n = 0;
  bool header = false;
  while (std::getline(in, line)) {
    n++;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    const std::string where = std::string(kIndexName) + " line " + std::to_string(n);
    if (!header) {
      if (line == "mcgpak fastfile") index.kind = Kind::FastFile;
      else if (line == "mcgpak packetfile") index.kind = Kind::PacketFile;
      else throw Error(where + ": the first line should be \"mcgpak fastfile\" or \"mcgpak packetfile\"");
      header = true;
      continue;
    }
    if (index.kind == Kind::PacketFile && (line == "checksum yes" || line == "checksum no")) {
      index.checksum = line == "checksum yes";
      continue;
    }
    const size_t space = line.find(' ');
    IndexLine l{line.substr(0, space), space == std::string::npos ? "" : line.substr(space + 1)};
    if (l.storage == "empty" && index.kind == Kind::PacketFile && l.name.empty()) {
      index.lines.push_back(l);
      continue;
    }
    if (l.storage != "stored" && l.storage != "packed" && l.storage != "auto")
      throw Error(where + ": \"" + line + "\": should be stored, packed or auto, then the " +
                  (index.kind == Kind::FastFile ? "entry's name" : "packet's file") +
                  (index.kind == Kind::PacketFile ? " (or empty, alone)" : ""));
    if (l.name.empty()) throw Error(where + ": \"" + line + "\": no name after it");
    index.lines.push_back(l);
  }
  if (!header) throw Error(file.string() + ": empty");
  return index;
}

// Every file under the folder but the index, by its path there, sorted.
std::vector<fs::path> filesUnder(const fs::path& folder, bool recursive) {
  std::vector<fs::path> out;
  std::error_code ec;
  if (!fs::is_directory(folder, ec)) throw Error(folder.string() + ": no such folder");
  auto take = [&](const fs::directory_entry& d) {
    if (!d.is_regular_file()) return;
    fs::path rel = fs::relative(d.path(), folder);
    if (rel == kIndexName) return;
    out.push_back(rel);
  };
  if (recursive)
    for (const auto& d : fs::recursive_directory_iterator(folder)) take(d);
  else
    for (const auto& d : fs::directory_iterator(folder)) take(d);
  std::sort(out.begin(), out.end());
  return out;
}

// The archive written beside its place, read back, then moved into it; nothing left behind on a failure.
template <class Write>
void replaceWith(const fs::path& archive, Write write) {
  fs::path partial = archive;
  partial += ".partial";
  std::error_code ec;
  try {
    write(partial);
    fs::rename(partial, archive, ec);
    if (ec) throw Error(archive.string() + ": can't write it (" + ec.message() + ")");
  } catch (...) {
    fs::remove(partial, ec);
    throw;
  }
}

// ---- Packing.

struct Source {
  std::string storage;  // stored, packed, auto (empty: a packet file's empty slot)
  std::string name;     // the entry's name (FastFile), or the file (packet file)
  fs::path file;
};

std::vector<uint8_t> loadSource(const Source& s) {
  const uintmax_t n = lengthOf(s.file);
  if (n > kMaxUnpacked) throw Error(s.file.string() + ": larger than this tool packs (256 MB)");
  return readAt(s.file, 0, n);
}

// The bytes packed with the game's own packer (LZCompress, lib\lzcomp.cpp).
std::vector<uint8_t> lzPack(const std::vector<uint8_t>& bytes) {
  std::vector<uint8_t> out(bytes.size() * 2 + 16);
  const int32_t n = LZCompress(out.data(), bytes.data(), uint32_t(bytes.size()));
  if (n < 0) throw Error("not enough memory to pack");
  out.resize(size_t(n));
  return out;
}

void packFastFile(const std::vector<Source>& sources, const fs::path& archive) {
  std::set<std::string> seen;
  for (const Source& s : sources) {
    if (s.name.size() >= kNameRoom)
      throw Error("\"" + s.name + "\": the name is " + std::to_string(s.name.size()) +
                  " characters; a FastFile holds 249 at most");
    if (!seen.insert(lower(s.name)).second) throw Error("two entries are named \"" + s.name + "\" (case ignored)");
  }
  replaceWith(archive, [&](const fs::path& out) {
    std::vector<uint8_t> table, data;
    put32(table, uint32_t(sources.size()));
    const uint64_t tableEnd = 4 + uint64_t(sources.size()) * kEntrySize;
    std::vector<std::vector<uint8_t>> originals;
    for (const Source& s : sources) {
      std::vector<uint8_t> bytes = loadSource(s);
      std::vector<uint8_t> stored = bytes;
      if (s.storage != "stored" && !bytes.empty()) {
        std::vector<uint8_t> packed = lzPack(bytes);
        // Packed when asked (unless it comes out the same size: the reader would take it as stored), or when smaller.
        if (s.storage == "packed" ? packed.size() != bytes.size() : packed.size() < bytes.size()) stored = packed;
      }
      const uint64_t at = tableEnd + data.size();
      if (at + stored.size() > 0x7fffffff) throw Error(archive.string() + ": would be larger than 2 GB");
      put32(table, uint32_t(at));
      put32(table, uint32_t(stored.size()));
      put32(table, uint32_t(bytes.size()));
      char name[kNameRoom] = {};
      std::memcpy(name, s.name.data(), s.name.size());
      table.insert(table.end(), name, name + kNameRoom);
      data.insert(data.end(), stored.begin(), stored.end());
      originals.push_back(std::move(bytes));
    }
    table.insert(table.end(), data.begin(), data.end());
    writeAll(out, table);
    FastReader back(out);
    for (uint32_t i = 0; i < originals.size(); i++)
      if (back.read(i) != originals[i]) throw Error(sources[i].name + ": read back other bytes than it was given");
  });
}

void packPacketFile(const std::vector<Source>& sources, bool checksum, const fs::path& archive) {
  if (sources.size() > (kMaxPacketFile - 8) / 4) throw Error("too many packets for a packet file");
  replaceWith(archive, [&](const fs::path& out) {
    std::vector<std::vector<uint8_t>> originals(sources.size());
    {
      PacketFile pf;
      if (pf.create(out.string().c_str()) != 0) throw Error(out.string() + ": can't write it");
      pf.reserve(int32_t(sources.size()), checksum ? 1 : 0);
      for (uint32_t i = 0; i < sources.size(); i++) {
        const Source& s = sources[i];
        if (s.storage == "empty") continue;
        originals[i] = loadSource(s);
        std::vector<uint8_t> bytes = originals[i];  // (writePacket unpacks its check into the buffer it packs)
        const uint8_t type = s.storage == "stored" ? STORAGE_RAW : s.storage == "packed" ? STORAGE_LZD : STORAGE_NULL;
        if (pf.writePacket(int32_t(i), bytes.data(), int32_t(bytes.size()), type) < 0)
          throw Error(s.file.string() + ": can't write it into the packet file");
        if (pf.getLength() > kMaxPacketFile) throw Error(archive.string() + ": would be larger than 512 MB");
      }
      pf.close();
    }
    PacketReader back(out);
    if (back.checksum() != checksum) throw Error(archive.string() + ": its checksum didn't come out as asked");
    for (uint32_t i = 0; i < sources.size(); i++) {
      const Source& s = sources[i];
      const uint32_t type = back.table()[i].type;
      const bool asked = s.storage == "empty"    ? type == STORAGE_NULL
                         : s.storage == "stored" ? type == STORAGE_RAW
                         : s.storage == "packed" ? type == STORAGE_LZD
                                                 : type != STORAGE_NULL;
      if (!asked) throw Error("packet " + std::to_string(i) + ": stored otherwise than asked");
      if (s.storage != "empty" && back.read(i) != originals[i])
        throw Error("packet " + std::to_string(i) + " (" + s.name + "): read back other bytes than it was given");
    }
  });
}

bool endsWithPak(const fs::path& p) { return lower(p.extension().string()) == ".pak"; }

}  // namespace

Kind kindOf(const fs::path& archive) {
  const uintmax_t len = lengthOf(archive);
  if (len >= 4 && u32(readAt(archive, 0, 4).data()) == PACKET_MAGIC) return Kind::PacketFile;
  return endsWithPak(archive) ? Kind::PacketFile : Kind::FastFile;
}

Listing list(const fs::path& archive) {
  Listing out;
  out.kind = kindOf(archive);
  if (out.kind == Kind::FastFile) {
    for (const FastEntry& e : fastTable(archive))
      out.items.push_back({e.name, e.realSize, e.size, e.packed() ? "packed" : "stored"});
    return out;
  }
  const std::vector<PacketEntry> table = packetTable(archive, &out.checksum);
  for (uint32_t i = 0; i < table.size(); i++) {
    const PacketEntry& e = table[i];
    out.items.push_back({std::to_string(i), e.unpacked, e.end - e.offset, storageName(e.type)});
  }
  return out;
}

void unpack(const fs::path& archive, const fs::path& folder) {
  try {
    if (kindOf(archive) == Kind::FastFile) {
      FastReader r(archive);
      std::map<std::string, std::string> taken;  // each loose file's path, case ignored, and the entry it holds
      for (const FastEntry& e : r.table()) {
        const std::string key = lower(entryPath(e.name).generic_string());
        if (key == lower(kIndexName)) throw Error("an entry is named " + std::string(kIndexName));
        if (!taken.emplace(key, e.name).second)
          throw Error("two entries are named \"" + e.name + "\" (case ignored): one loose file can't hold both");
      }
      OutFolder made(folder);
      std::string index = "mcgpak fastfile\n# One line per entry, in the archive's order: stored, packed or auto (packed\n"
                          "# when that is smaller), then its name as the game asks for it. Files in the folder that\n"
                          "# no line names are added after these, each auto.\n";
      for (uint32_t i = 0; i < r.table().size(); i++) {
        const FastEntry& e = r.table()[i];
        const fs::path out = folder / entryPath(e.name);
        fs::create_directories(out.parent_path());
        writeAll(out, r.read(i));
        index += std::string(e.packed() ? "packed " : "stored ") + e.name + "\n";
      }
      writeAll(folder / kIndexName, std::vector<uint8_t>(index.begin(), index.end()));
      made.done();
      return;
    }
    PacketReader r(archive);
    OutFolder made(folder);
    const size_t width = std::max<size_t>(5, std::to_string(r.table().size()).size());
    std::string index = std::string("mcgpak packetfile\nchecksum ") + (r.checksum() ? "yes" : "no") +
                        "\n# One line per packet, in order: stored, packed or auto (packed when that is smaller),\n"
                        "# then its file; or empty, alone, for an empty slot.\n";
    for (uint32_t i = 0; i < r.table().size(); i++) {
      const uint32_t type = r.table()[i].type;
      if (type == STORAGE_NULL) {
        index += "empty\n";
        continue;
      }
      std::string name = std::to_string(i);
      name.insert(0, width - name.size(), '0');
      name += ".bin";
      writeAll(folder / name, r.read(i));
      index += std::string(storageName(type)) + " " + name + "\n";
    }
    writeAll(folder / kIndexName, std::vector<uint8_t>(index.begin(), index.end()));
    made.done();
  } catch (const fs::filesystem_error& e) {
    throw Error(e.what());
  }
}

void pack(const fs::path& folder, const fs::path& archive) {
  try {
    std::error_code ec;
    if (!fs::is_directory(folder, ec)) throw Error(folder.string() + ": no such folder");
    const fs::path indexFile = folder / kIndexName;
    const bool haveIndex = fs::exists(indexFile, ec);
    Index index;
    if (haveIndex) index = readIndex(indexFile);
    else index.kind = endsWithPak(archive) ? Kind::PacketFile : Kind::FastFile;
    std::vector<Source> sources;
    if (index.kind == Kind::FastFile) {
      std::set<std::string> named;
      for (const IndexLine& l : index.lines) {
        const fs::path rel = entryPath(l.name);
        if (!fs::is_regular_file(folder / rel, ec))
          throw Error(std::string(kIndexName) + " names \"" + l.name + "\", which isn't in the folder");
        named.insert(lower(rel.generic_string()));
        sources.push_back({l.storage, l.name, folder / rel});
      }
      for (const fs::path& rel : filesUnder(folder, true))
        if (!named.count(lower(rel.generic_string()))) sources.push_back({"auto", entryName(rel), folder / rel});
      packFastFile(sources, archive);
      return;
    }
    if (haveIndex) {
      for (const IndexLine& l : index.lines) {
        if (l.storage != "empty" && !fs::is_regular_file(folder / l.name, ec))
          throw Error(std::string(kIndexName) + " names \"" + l.name + "\", which isn't in the folder");
        sources.push_back({l.storage, l.name, folder / l.name});
      }
    } else {
      for (const fs::path& rel : filesUnder(folder, false)) sources.push_back({"auto", rel.string(), folder / rel});
    }
    packPacketFile(sources, index.checksum, archive);
  } catch (const fs::filesystem_error& e) {
    throw Error(e.what());
  }
}

}  // namespace mcgpak
