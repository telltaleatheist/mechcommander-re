// mcgpak (tools/mcgpak): round trips through the port's readers, and bad archives refused with a reason, never read
// past (run under ASan too). And LZDecomp's bound on its output (FIX (A)), which the tool's reads rely on.
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "Lib/Packet.h"
#include "Lib/lzcomp.h"
#include "Lib/lzdecomp.h"
#include "check.h"
#include "mcgpak.h"

namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;

fs::path fresh(const std::string& name) {
  fs::path p = fs::path(MCG_TEST_TMP) / ("mcgpak-" + name);
  fs::remove_all(p);
  return p;
}

void put(const fs::path& p, const Bytes& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}
void put(const fs::path& p, const std::string& s) { put(p, Bytes(s.begin(), s.end())); }

Bytes get(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(in), {});
}

void put32(Bytes& b, uint32_t v) {
  for (int i = 0; i < 4; i++) b.push_back(uint8_t(v >> (8 * i)));
}
uint32_t get32(const Bytes& b, size_t at) {
  return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
}
void set32(Bytes& b, size_t at, uint32_t v) {
  for (int i = 0; i < 4; i++) b[at + size_t(i)] = uint8_t(v >> (8 * i));
}

// Text that packs well, and bytes that don't (a fixed generator, so every run is the same).
Bytes text(size_t n) {
  const std::string line = "unit 1 moves to the ridge; unit 2 holds the bridge at 47, 112.\r\n";
  Bytes b;
  while (b.size() < n) b.insert(b.end(), line.begin(), line.end());
  b.resize(n);
  return b;
}
Bytes noise(size_t n, uint32_t seed) {
  Bytes b(n);
  for (uint8_t& c : b) c = uint8_t((seed = seed * 1664525u + 1013904223u) >> 24);
  return b;
}

// The tool's message for `fn`, or "" when it didn't refuse.
template <class F>
std::string refusal(F fn) {
  try {
    fn();
  } catch (const mcgpak::Error& e) {
    return e.what();
  }
  return "";
}
bool says(const std::string& message, const char* part) {
  if (message.find(part) != std::string::npos) return true;
  std::printf("  the message: %s\n  hasn't: %s\n", message.c_str(), part);
  return false;
}

// A FastFile made by hand: count, the entries (offset, size, real size, name), then `data`.
struct Entry {
  uint32_t offset, size, real;
  std::string name;
};
Bytes fastFile(const std::vector<Entry>& entries, const Bytes& data) {
  Bytes b;
  put32(b, uint32_t(entries.size()));
  for (const Entry& e : entries) {
    put32(b, e.offset);
    put32(b, e.size);
    put32(b, e.real);
    uint8_t name[250] = {};
    std::memcpy(name, e.name.data(), std::min<size_t>(e.name.size(), 250));
    b.insert(b.end(), name, name + 250);
  }
  b.insert(b.end(), data.begin(), data.end());
  return b;
}

Bytes lzPack(const Bytes& in) {
  Bytes out(in.size() * 2 + 16);
  out.resize(size_t(LZCompress(out.data(), in.data(), uint32_t(in.size()))));
  return out;
}

}  // namespace

// A folder of files, one packing well, one not, one empty, two in subfolders, packed into a FastFile; listed;
// unpacked to the same files and an index; packed again from that to the same archive, byte for byte.
TEST(mcgpak_fastfile_round_trip) {
  const fs::path dir = fresh("ff"), src = dir / "src", out = dir / "out";
  put(src / "data" / "missions" / "m01.abl", text(70000));
  put(src / "data" / "art" / "noise.bin", noise(5000, 7));
  put(src / "empty.txt", Bytes{});
  put(src / "readme.txt", std::string("short"));
  const fs::path archive = dir / "test.fst";
  EXPECT(refusal([&] { mcgpak::pack(src, archive); }).empty());
  EXPECT(!fs::exists(dir / "test.fst.partial"));

  const mcgpak::Listing l = mcgpak::list(archive);
  EXPECT(l.kind == mcgpak::Kind::FastFile);
  EXPECT(l.items.size() == 4);
  if (l.items.size() == 4) {
    EXPECT(l.items[0].name == "data\\art\\noise.bin" && l.items[0].storage == "stored" && l.items[0].size == 5000);
    EXPECT(l.items[1].name == "data\\missions\\m01.abl" && l.items[1].storage == "packed");
    EXPECT(l.items[1].size == 70000 && l.items[1].inArchive < 70000 / 4);
    EXPECT(l.items[2].name == "empty.txt" && l.items[2].size == 0 && l.items[2].storage == "stored");
    EXPECT(l.items[3].name == "readme.txt");
  }

  EXPECT(refusal([&] { mcgpak::unpack(archive, out); }).empty());
  EXPECT(get(out / "data" / "missions" / "m01.abl") == text(70000));
  EXPECT(get(out / "data" / "art" / "noise.bin") == noise(5000, 7));
  EXPECT(fs::exists(out / "empty.txt") && fs::file_size(out / "empty.txt") == 0);
  EXPECT(get(out / "readme.txt") == Bytes({'s', 'h', 'o', 'r', 't'}));
  const Bytes index = get(out / mcgpak::kIndexName);
  const std::string indexText(index.begin(), index.end());
  EXPECT(indexText.rfind("mcgpak fastfile\n", 0) == 0);
  EXPECT(indexText.find("packed data\\missions\\m01.abl\n") != std::string::npos);

  const fs::path again = dir / "again.fst";
  EXPECT(refusal([&] { mcgpak::pack(out, again); }).empty());
  EXPECT(get(again) == get(archive));

  // Not into a folder with something in it.
  EXPECT(says(refusal([&] { mcgpak::unpack(archive, out); }), "not empty"));
}

// The index's order and storage are kept: "stored" for a file that would pack, "packed" for one that wouldn't
// (bigger, still read back the same), and a file the index doesn't name added after its lines.
TEST(mcgpak_fastfile_index_order_and_storage) {
  const fs::path dir = fresh("ff-index"), src = dir / "src";
  put(src / "b.txt", text(4000));
  put(src / "a.bin", noise(3000, 3));
  put(src / "new" / "c.txt", text(100));
  put(src / mcgpak::kIndexName, std::string("mcgpak fastfile\r\n# a comment\r\nstored b.txt\r\npacked a.bin\r\n"));
  const fs::path archive = dir / "x.fst";
  EXPECT(refusal([&] { mcgpak::pack(src, archive); }).empty());
  const mcgpak::Listing l = mcgpak::list(archive);
  EXPECT(l.items.size() == 3);
  if (l.items.size() == 3) {
    EXPECT(l.items[0].name == "b.txt" && l.items[0].storage == "stored");
    EXPECT(l.items[1].name == "a.bin" && l.items[1].storage == "packed" && l.items[1].inArchive > 3000);
    EXPECT(l.items[2].name == "new\\c.txt");
  }
  const fs::path out = dir / "out";
  EXPECT(refusal([&] { mcgpak::unpack(archive, out); }).empty());
  EXPECT(get(out / "a.bin") == noise(3000, 3));
  EXPECT(get(out / "new" / "c.txt") == text(100));

  // A line naming a file that isn't there, and a line that isn't one.
  put(src / mcgpak::kIndexName, std::string("mcgpak fastfile\nstored gone.txt\n"));
  EXPECT(says(refusal([&] { mcgpak::pack(src, dir / "y.fst"); }), "gone.txt\", which isn't in the folder"));
  put(src / mcgpak::kIndexName, std::string("mcgpak fastfile\nsquashed b.txt\n"));
  EXPECT(says(refusal([&] { mcgpak::pack(src, dir / "y.fst"); }), "line 2"));
  put(src / mcgpak::kIndexName, std::string("mcgpak zipfile\n"));
  EXPECT(says(refusal([&] { mcgpak::pack(src, dir / "y.fst"); }), "line 1"));
  EXPECT(!fs::exists(dir / "y.fst") && !fs::exists(dir / "y.fst.partial"));
}

// Packets stored, packed, auto and empty (the first and the last too), with a checksum; unpacked and packed again
// to the same file. Without an index, a folder's files in order, as auto.
TEST(mcgpak_packetfile_round_trip) {
  const fs::path dir = fresh("pak"), src = dir / "src";
  put(src / "a.bin", text(9000));
  put(src / "b.bin", noise(2000, 11));
  put(src / "c.bin", text(500));
  put(src / "d.bin", noise(64, 5));
  put(src / "zero.bin", Bytes{});
  put(src / mcgpak::kIndexName, std::string("mcgpak packetfile\nchecksum yes\nempty\nauto a.bin\nauto b.bin\nempty\n"
                                            "stored c.bin\npacked d.bin\nstored zero.bin\npacked a.bin\nempty\n"));
  const fs::path archive = dir / "test.pak";
  EXPECT(refusal([&] { mcgpak::pack(src, archive); }).empty());
  const mcgpak::Listing l = mcgpak::list(archive);
  EXPECT(l.kind == mcgpak::Kind::PacketFile && l.checksum);
  const char* want[] = {"empty", "packed", "stored", "empty", "stored", "packed", "stored", "packed", "empty"};
  EXPECT(l.items.size() == 9);
  for (size_t i = 0; i < l.items.size() && i < 9; i++) EXPECT(l.items[i].storage == want[i]);
  if (l.items.size() == 9) {
    EXPECT(l.items[1].size == 9000 && l.items[1].inArchive < 9000 / 4);
    EXPECT(l.items[5].size == 64 && l.items[5].inArchive > 64);
    EXPECT(l.items[0].inArchive == 0 && l.items[8].inArchive == 0);
  }

  const fs::path out = dir / "out";
  EXPECT(refusal([&] { mcgpak::unpack(archive, out); }).empty());
  EXPECT(get(out / "00001.bin") == text(9000));
  EXPECT(get(out / "00002.bin") == noise(2000, 11));
  EXPECT(get(out / "00005.bin") == noise(64, 5));
  EXPECT(fs::file_size(out / "00006.bin") == 0);
  EXPECT(!fs::exists(out / "00000.bin") && !fs::exists(out / "00008.bin"));
  const fs::path again = dir / "again.pak";
  EXPECT(refusal([&] { mcgpak::pack(out, again); }).empty());
  EXPECT(get(again) == get(archive));

  // No index: the files in name order, each auto, no checksum.
  const fs::path plain = dir / "plain";
  put(plain / "1.bin", text(3000));
  put(plain / "2.bin", noise(100, 1));
  EXPECT(refusal([&] { mcgpak::pack(plain, dir / "plain.pak"); }).empty());
  const mcgpak::Listing p = mcgpak::list(dir / "plain.pak");
  EXPECT(p.items.size() == 2 && !p.checksum);
  if (p.items.size() == 2) EXPECT(p.items[0].storage == "packed" && p.items[1].storage == "stored");
}

// Damaged FastFiles: each refused with what is wrong, before the game's reader is given it.
TEST(mcgpak_bad_fastfiles) {
  const fs::path dir = fresh("bad-ff");
  fs::create_directories(dir);
  auto refused = [&](const char* name, const Bytes& b) {
    put(dir / name, b);
    std::string why = refusal([&] { mcgpak::unpack(dir / name, dir / (std::string(name) + "-out")); });
    if (why.empty()) std::printf("  %s: not refused\n", name);
    else EXPECT(!fs::exists(dir / (std::string(name) + "-out")));  // nothing made
    return why;
  };
  const Bytes body = text(1000), packed = lzPack(body);
  const uint32_t at = 4 + 262;
  EXPECT(says(refused("short.fst", {1, 0}), "too short"));
  Bytes count = fastFile({{at, 10, 10, "a"}}, text(10));
  set32(count, 0, 5000);
  EXPECT(says(refused("count.fst", count), "its count (5,000) needs a table"));
  set32(count, 0, 0xffffffff);
  EXPECT(says(refused("count2.fst", count), "needs a table"));
  EXPECT(says(refused("past.fst", fastFile({{at, 11, 11, "a"}}, text(10))), "run past the archive's end"));
  EXPECT(says(refused("far.fst", fastFile({{0x7ffffff0, 10, 10, "a"}}, text(10))), "run past"));
  EXPECT(says(refused("neg.fst", fastFile({{at, 0x80000000u, 10, "a"}}, text(10))), "negative"));
  EXPECT(says(refused("intable.fst", fastFile({{0, 10, 10, "a"}}, text(10))), "inside the table"));
  EXPECT(says(refused("noname.fst", fastFile({{at, 10, 10, ""}}, text(10))), "has no name"));
  EXPECT(says(refused("longname.fst", fastFile({{at, 10, 10, std::string(250, 'x')}}, text(10))),
              "doesn't end within its 250 bytes"));
  EXPECT(says(refused("huge.fst", fastFile({{at, uint32_t(packed.size()), 0x7fffffff, "a"}}, packed)),
              "more than this tool unpacks"));
  // A packed entry whose stream gives more than its table says (bounded: FIX (A)), and one that gives less.
  EXPECT(says(refused("more.fst", fastFile({{at, uint32_t(packed.size()), 999, "a"}}, packed)),
              "don't unpack to the 999 bytes"));
  EXPECT(says(refused("less.fst", fastFile({{at, uint32_t(packed.size()), 1001, "a"}}, packed)),
              "don't unpack to the 1,001 bytes"));
  // Garbage packed: whatever it unpacks to, not the size the table says, and nothing read or written past.
  const Bytes junk = noise(4000, 99);
  EXPECT(says(refused("junk.fst", fastFile({{at, 4000, 60000, "a"}}, junk)), "don't unpack"));
  // Names that would write outside the folder, or two the same.
  EXPECT(says(refused("up.fst", fastFile({{at, 10, 10, "..\\..\\evil.txt"}}, text(10))), "can't be a file under"));
  EXPECT(says(refused("drive.fst", fastFile({{at, 10, 10, "c:\\evil.txt"}}, text(10))), "can't be a file under"));
  EXPECT(says(refused("root.fst", fastFile({{at, 10, 10, "\\evil.txt"}}, text(10))), "can't be a file under"));
  EXPECT(says(refused("ctl.fst", fastFile({{at, 10, 10, "a\tb"}}, text(10))), "control character"));
  const uint32_t at2 = 4 + 2 * 262;
  EXPECT(says(refused("twice.fst", fastFile({{at2, 10, 10, "Data\\A.txt"}, {at2, 10, 10, "data\\a.TXT"}}, text(10))),
              "two entries are named"));
  EXPECT(!fs::exists(dir.parent_path() / "evil.txt") && !fs::exists(dir / "evil.txt"));
  // Random bytes, and every cut of a good archive: refused or read, never past.
  for (uint32_t seed = 1; seed <= 40; seed++) {
    put(dir / "random.fst", noise(seed * 37, seed));
    refusal([&] { mcgpak::list(dir / "random.fst"); });
  }
  Bytes both = packed;
  both.insert(both.end(), {1, 2, 3, 4, 5});
  const Bytes good =
      fastFile({{at2, uint32_t(packed.size()), 1000, "a"}, {at2 + uint32_t(packed.size()), 5, 5, "b"}}, both);
  for (size_t cut = 0; cut < good.size(); cut += 7) {
    put(dir / "cut.fst", Bytes(good.begin(), good.begin() + std::ptrdiff_t(cut)));
    fs::remove_all(dir / "cut-out");
    EXPECT(!refusal([&] { mcgpak::unpack(dir / "cut.fst", dir / "cut-out"); }).empty());
  }
  EXPECT(says(refusal([&] { mcgpak::list(dir / "none.fst"); }), "no such file"));
}

// Damaged packet files: each refused with what is wrong.
TEST(mcgpak_bad_packetfiles) {
  const fs::path dir = fresh("bad-pak"), src = dir / "src";
  put(src / "a.bin", text(3000));
  put(src / "b.bin", noise(300, 2));
  put(src / mcgpak::kIndexName, std::string("mcgpak packetfile\nchecksum no\nauto a.bin\nempty\nauto b.bin\n"));
  EXPECT(refusal([&] { mcgpak::pack(src, dir / "good.pak"); }).empty());
  const Bytes good = get(dir / "good.pak");  // magic, 20, three entries, the packets
  auto refused = [&](const char* name, const Bytes& b) {
    put(dir / name, b);
    return refusal([&] { mcgpak::unpack(dir / name, dir / (std::string(name) + "-out")); });
  };
  EXPECT(says(refused("short.pak", Bytes(good.begin(), good.begin() + 8)), "too short"));
  Bytes b = good;
  b[0] ^= 1;
  EXPECT(says(refused("magic.pak", b), "neither 0xfeedface nor its checksum"));
  b = good;
  set32(b, 4, 7);
  EXPECT(says(refused("end.pak", b), "its table's end (7)"));
  set32(b, 4, 0x7ffffff0);
  EXPECT(says(refused("end2.pak", b), "isn't a place in it"));
  b = good;
  set32(b, 8, 0x20000000u | 20);  // type 1
  EXPECT(says(refused("type.pak", b), "storage type 1"));
  b = good;
  set32(b, 8, 4);
  EXPECT(says(refused("intable.pak", b), "inside the table"));
  b = good;
  set32(b, 16, uint32_t(good.size()) + 10);
  EXPECT(says(refused("past.pak", b), "runs past the file's end"));
  b = good;
  set32(b, 12, (7u << 29) | ((get32(good, 16) & 0x1fffffff) + 1));  // the empty slot starts after packet 2 does
  EXPECT(says(refused("order.pak", b), "packet 1: it ends"));
  b = good;
  const uint32_t first = 20;  // packet 0, packed: its unpacked size first
  set32(b, first, 0x7fffffff);
  EXPECT(says(refused("huge.pak", b), "more than this tool unpacks"));
  set32(b, first, 2999);
  EXPECT(says(refused("more.pak", b), "don't unpack to the 2,999 bytes"));
  b = good;
  for (size_t i = first + 4; i < first + 40; i++) b[i] = uint8_t(i * 13);
  EXPECT(says(refused("junk.pak", b), "don't unpack"));
  for (size_t cut = 0; cut < good.size(); cut += 5) {
    put(dir / "cut.pak", Bytes(good.begin(), good.begin() + std::ptrdiff_t(cut)));
    fs::remove_all(dir / "cut-out");
    refusal([&] { mcgpak::unpack(dir / "cut.pak", dir / "cut-out"); });  // refused, or read what is there
  }
  // A checksum: a good one is read, a wrong one refused.
  put(src / mcgpak::kIndexName, std::string("mcgpak packetfile\nchecksum yes\nauto a.bin\n"));
  EXPECT(refusal([&] { mcgpak::pack(src, dir / "sum.pak"); }).empty());
  b = get(dir / "sum.pak");
  EXPECT(mcgpak::list(dir / "sum.pak").checksum);
  b.back() ^= 0x40;
  EXPECT(says(refused("sum-bad.pak", b), "nor its checksum"));
}

// Packing refuses what a FastFile can't hold: a name of 250 characters or more (the field's 250 bytes keep its end),
// and two files whose names differ only in case (the game finds the first).
TEST(mcgpak_pack_refusals) {
  const fs::path dir = fresh("pack-bad"), src = dir / "src";
  const std::string a(120, 'a'), b(120, 'b');
  put(src / a / b / "123456789", text(10));  // 120 + 1 + 120 + 1 + 9 = 251
  EXPECT(says(refusal([&] { mcgpak::pack(src, dir / "x.fst"); }), "holds 249 at most"));
  fs::remove_all(src);
  put(src / a / b / "1234567", text(10));  // 249: fits
  EXPECT(refusal([&] { mcgpak::pack(src, dir / "x.fst"); }).empty());
  EXPECT(mcgpak::list(dir / "x.fst").items.at(0).name.size() == 249);
  put(src / mcgpak::kIndexName, std::string("mcgpak fastfile\nstored ../outside.txt\n"));
  EXPECT(says(refusal([&] { mcgpak::pack(src, dir / "y.fst"); }), "can't be a file under"));
  EXPECT(says(refusal([&] { mcgpak::pack(dir / "nothing", dir / "y.fst"); }), "no such folder"));
  EXPECT(!fs::exists(dir / "y.fst") && !fs::exists(dir / "y.fst.partial"));
}

// FIX (A): LZDecomp writes no further than the room it is given, and says so with room + 1; a stream that fits
// gives its size as before. Each buffer exactly its size, so ASan sees a byte past it.
TEST(lzdecomp_bounded_output) {
  const Bytes body = text(5000), packed = lzPack(body);
  for (unsigned long room : {0ul, 1ul, 2ul, 63ul, 64ul, 4095ul, 4999ul}) {
    std::unique_ptr<uint8_t[]> out(new uint8_t[room ? room : 1]);
    const long n = LZDecomp(out.get(), packed.data(), packed.size(), room);
    EXPECT(n == long(room) + 1);
    EXPECT(std::memcmp(out.get(), body.data(), room) == 0);
  }
  std::unique_ptr<uint8_t[]> out(new uint8_t[5000]);
  EXPECT(LZDecomp(out.get(), packed.data(), packed.size(), 5000) == 5000);
  EXPECT(std::memcmp(out.get(), body.data(), 5000) == 0);
  EXPECT(LZDecomp(out.get(), packed.data(), packed.size()) == 5000);  // no room given: as the original
  // Garbage: within the room whatever it holds.
  for (uint32_t seed = 1; seed <= 200; seed++) {
    const Bytes junk = noise(64 + seed * 5, seed);
    std::unique_ptr<uint8_t[]> small(new uint8_t[100]);
    EXPECT(LZDecomp(small.get(), junk.data(), junk.size(), 100) <= 101);
  }
}
