// The launcher contract (src/frontend/sdl/launcher.h): --status in each state, the program's own answer, an update from
// a served fake release (the kit's test keys and its file:/// stand-ins, nothing from the network), and the files
// record a package carries. No game files: the folders are made here.
#include <SDL3/SDL.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "file_url.h"
#include "frontend/sdl/launcher.h"
#include "rekit/folder_update.h"
#include "rekit/hash.h"
#include "rekit/manifest.h"
#include "rekit/player_files.h"
#include "rekit/program_record.h"
#include "rekit/sdl/uninstall_serve.h"
#include "rekit/sdl/update_serve.h"
#include "rekit/status.h"
#include "rekit/update.h"
#include "test_keys.h"

#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
namespace L = sdlfe::launcher;

namespace {

fs::path scratch(const char* name) {
  const fs::path d = fs::path(MCG_TEST_TMP) / name;
  fs::remove_all(d);
  fs::create_directories(d);
  return d;
}
void put(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}
std::string read(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
std::string sha(const std::string& s) { return rekit::sha256_hex(reinterpret_cast<const uint8_t*>(s.data()), s.size()); }

}  // namespace

TEST(launcher_status_in_each_state) {
  const fs::path d = scratch("launcher_status");
  const rekit::sdl::UpdateSource none;
  // Nothing there: missing. The program's own version is the status's, without the tag prefix.
  rekit::Status s = L::status("mcg-v1.2.3", (d / "empty").string(), none);
  EXPECT(s.game == "mcg" && s.version == "1.2.3" && s.state == rekit::Status::kMissing && s.where.empty());
  fs::create_directories(d / "empty");
  s = L::status("mcg-v1.2.3", (d / "empty").string(), none);
  EXPECT(s.state == rekit::Status::kMissing);
  // The program alone: incomplete, saying what is missing (any case: setup's check, tests/test_setup.cpp).
  put(d / "half" / "mcx.exe", "MZ");
  s = L::status("mcg-v1.2.3", (d / "half").string(), none);
  EXPECT(s.state == rekit::Status::kIncomplete && s.where == (d / "half").string() && !s.missing.empty());
  // Everything the game opens at its start: ready; the files' version is unknown for an exe that is not the disc's.
  for (const char* f : {"MCX.EXE", "ART.FST", "MISSION.FST", "MISC.FST", "TERRAIN.FST", "SHAPES.FST", "SYSTEM.CFG",
                        "DATA/ART/ART.PAK", "DATA/SPRITES/SPRITES.PAK", "DATA/TILES/GTILES90.PAK"})
    put(d / "full" / f, "MZ");
  s = L::status("mcg-v1.2.3", (d / "full").string(), none);
  EXPECT(s.state == rekit::Status::kReady && s.where == (d / "full").string() && s.data.empty());
  // A development build says its commit; with no update source it serves no update.
  s = L::status("aa04801-dirty", (d / "full").string(), none);
  EXPECT(s.version == "aa04801-dirty" && s.update == 0);
  // The folder is --game, else the current folder: the one lookup.
  EXPECT(L::gameFolder({"--status", "--game", (d / "full").string()}) == (d / "full").lexically_normal().string());
  EXPECT(L::gameFolder({"--status"}) == fs::current_path().lexically_normal().string());
  EXPECT(L::serves({"--status"}) && L::serves({"--game", "x", "--update", "--to", "mcg-v1"}) && !L::serves({"--game", "x"}));
}

#if !defined(_WIN32)
TEST(launcher_the_program_answers_status_and_prints_json_only) {
  const fs::path d = scratch("launcher_program");
  for (const char* f : {"MCX.EXE", "ART.FST", "MISSION.FST", "MISC.FST", "TERRAIN.FST", "SHAPES.FST", "SYSTEM.CFG",
                        "DATA/ART/ART.PAK", "DATA/SPRITES/SPRITES.PAK", "DATA/TILES/GTILES90.PAK"})
    put(d / "game" / f, "MZ");
  const std::string cmd = std::string("SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy '") + MCG_PROGRAM + "' --status --game '" +
                          (d / "game").string() + "' --write-dir '" + (d / "user").string() + "' 2>/dev/null";
  std::string out;
  int status = -1;
  if (FILE* pipe = popen(cmd.c_str(), "r")) {
    char buf[512];
    while (size_t n = fread(buf, 1, sizeof buf, pipe)) out.append(buf, n);
    status = pclose(pipe);
  }
  rekit::Status s;
  std::string error;
  EXPECT(status == 0 && std::count(out.begin(), out.end(), '\n') == 1);
  EXPECT(rekit::parse_status(out, &s, &error) && s.game == "mcg" && s.state == rekit::Status::kReady);
  EXPECT(!fs::exists(d / "user"));  // --status writes nothing
  EXPECT(!fs::exists(d / "scrn0001.tga"));
}
#endif

TEST(launcher_names_the_install_and_its_release_file) {
  using K = rekit::InstallKind;
  std::string file;
  // No release tag, or no program path: a development build with no release file.
  EXPECT(L::installKind("aa04801", "/apps/mcg", &file) == K::kDevelopment && file.empty());
  EXPECT(L::installKind("mcg-v1.0.0", "", &file) == K::kDevelopment);
  const fs::path d = scratch("launcher_kind");
  put(d / "build" / "mcg", "x"), put(d / "build" / "CMakeCache.txt", "");
  EXPECT(L::installKind("mcg-v1.0.0", (d / "build" / "mcg").string(), &file) == K::kDevelopment);
  put(d / "pkg" / "mcg", "x");
  const K kind = L::installKind("mcg-v1.0.0", (d / "pkg" / "mcg").string(), &file);
#if defined(__APPLE__)
  EXPECT(kind == K::kUnknown);  // a Mac copy is an app: not a loose program
#else
  EXPECT(kind == K::kFolder && file.find("MCG-Rebuild-{tag}-") == 0);
#endif
  EXPECT(L::releaseFile(K::kMacApp) == "MCG-Rebuild-{tag}-mac.dmg" && L::releaseFile(K::kAppImage) == "MCG-Rebuild-{tag}-x86_64.AppImage");
  EXPECT(L::releaseFile(K::kWindowsSetupUser) == "MCG-Rebuild-{tag}-setup.exe" && L::releaseFile(K::kDevelopment).empty());
  // The update recipe: this game's repo and tag prefix; nothing to update from a development build.
  const rekit::sdl::UpdateSource src = L::updateSource("mcg-v1.0.0", K::kAppImage, L::releaseFile(K::kAppImage), "");
  EXPECT(src.recipe.repo == "mechcommander-re" && src.recipe.tag_prefix == "mcg-v" && src.recipe.key == "mcg" && src.usable());
  EXPECT(!L::updateSource("aa04801", K::kDevelopment, "", "").usable());
  // No count is sent: the game has no switch for it.
  EXPECT(src.counts_on && !src.counts_on());
}

#if !defined(_WIN32)  // on Windows the install hands over to the kit's helper
namespace {
struct Answer {
  int exit = -1;
  rekit::UpdateMessage last;
  std::vector<std::string> steps;
};
// serve_update with stdout in a file, its lines read back.
Answer ask(const rekit::sdl::UpdateSource& src, rekit::InstallKind kind, const fs::path& user, const fs::path& out,
           const std::vector<std::string>& args) {
  Answer a;
  std::fflush(stdout);
  const int keep = dup(fileno(stdout));
  std::FILE* f = std::fopen(out.string().c_str(), "wb");
  dup2(fileno(f), fileno(stdout));
  a.exit = rekit::sdl::serve_update(src, kind, user.string(), args);
  std::fflush(stdout);
  dup2(keep, fileno(stdout));
  close(keep), std::fclose(f);
  std::ifstream in(out);
  for (std::string line; std::getline(in, line);) {
    rekit::UpdateMessage m;
    if (!rekit::parse_update_message(line, &m)) continue;
    if (m.done) a.last = m;
    else a.steps.push_back(m.step);
  }
  return a;
}
}  // namespace

// A release v1.4.0 of "MCG-Rebuild-{tag}-x86_64.AppImage" in a world of file:/// stand-ins signed with the kit's test keys:
// the launcher asks mcg --update --to mcg-v1.4.0 and the copy is replaced, its settings and saves backed up first.
TEST(launcher_updates_from_a_served_release) {
  const fs::path root = scratch("launcher_update");
  const std::string tag = "mcg-v1.4.0", pattern = L::releaseFile(rekit::InstallKind::kAppImage);
  const std::string name = rekit::release_file_name(pattern, tag), payload = "the new program";
  const fs::path rel = root / "github" / tag;
  put(rel / name, payload);
  const std::string sums = sha(payload) + "  " + name + "\n";
  put(rel / "SHA256SUMS", sums), put(rel / "SHA256SUMS.sig", test_keys::sign(sums, 1));
  std::string assets;
  for (const std::string& f : {name, std::string("SHA256SUMS"), std::string("SHA256SUMS.sig")})
    assets += std::string(assets.empty() ? "" : ",") + "{\"name\": \"" + f + "\", \"size\": " + std::to_string(fs::file_size(rel / f)) +
              ", \"browser_download_url\": \"" + file_url(rel / f) + "\"}";
  put(root / "github" / "mechcommander-re.json",
      "[{\"tag_name\": \"" + tag + "\", \"body\": \"New.\", \"html_url\": \"https://h.example/" + tag + "\", \"assets\": [" + assets + "]}]");
  const std::string cat = "{\"catalog\": 1, \"homes\": [{\"key\": \"gh\", \"releases\": \"" + file_url(root / "github" / "{repo}.json") +
                          "\", \"order\": 1}], \"games\": []}";
  put(root / "catalog.json", cat), put(root / "catalog.json.sig", test_keys::sign(cat, 1));

  const fs::path user = root / "user", app = root / "apps" / "MCG.AppImage";
  put(app, "the old program"), put(user / "mcg.cfg", "widescreen"), put(user / "data" / "savegame" / "A.sav", "progress");
  rekit::sdl::UpdateSource src = L::updateSource("mcg-v1.2.0", rekit::InstallKind::kAppImage, pattern, user.string());
  src.catalogs = {file_url(root / "catalog.json")};
  src.keys = {test_keys::public_key(1)};
  src.target = app.string(), src.temp = (root / "temp").string();
  src.allow_file = true, src.no_restart = false;
  // Refused: a tag that is not the newest, and no tag; the copy is unchanged.
  Answer a = ask(src, rekit::InstallKind::kAppImage, user, root / "out.txt", {"--to", "mcg-v1.3.0"});
  EXPECT(a.exit == 2 && !a.last.ok && read(app) == "the old program");
  a = ask(src, rekit::InstallKind::kAppImage, user, root / "out.txt", {"--to"});
  EXPECT(a.exit == 2 && !a.last.ok && read(app) == "the old program");
  // A build with no release tag refuses, whatever it is asked.
  rekit::sdl::UpdateSource dev = L::updateSource("aa04801", rekit::InstallKind::kDevelopment, "", user.string());
  a = ask(dev, rekit::InstallKind::kDevelopment, user, root / "out.txt", {"--to", tag});
  EXPECT(a.exit == 2 && !a.last.ok && read(app) == "the old program");
  // The newest: installed, the version on the last line, the settings and saves in the backup.
  a = ask(src, rekit::InstallKind::kAppImage, user, root / "out.txt", {"--to", tag});
  EXPECT(a.exit == 0 && a.last.ok && a.last.version == "1.4.0" && a.last.pending.empty());
  EXPECT(read(app) == payload);
  bool backed_cfg = false, backed_save = false;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::recursive_directory_iterator(user, ec)) {
    if (e.path().string().find("Backups") == std::string::npos) continue;
    backed_cfg = backed_cfg || e.path().filename() == "mcg.cfg";
    backed_save = backed_save || e.path().filename() == "A.sav";
  }
  EXPECT(backed_cfg && backed_save);
  EXPECT(read(user / rekit::kUpdateNoteName).find("agent=launcher") != std::string::npos);
}
#endif

#if !defined(_WIN32)  // Windows's own helper: the kit's tests
// MC1-459: a release's copy the launcher installed in a folder of its own, asked --uninstall: what the launcher installed
// goes, with its record; what the player put beside it, their saves and settings and the game's files stay. The program
// itself says it serves it, and refuses for a copy the launcher didn't install.
TEST(launcher_uninstall_removes_what_was_installed_and_keeps_the_players) {
  for (const bool saves : {false, true}) {
    const fs::path d = scratch(saves ? "launcher_uninstall_saves" : "launcher_uninstall"), copy = d / "MechCommander Gold Rebuild", user = d / "user";
    std::string error;
    fs::create_directories(copy);
    fs::copy_file(MCG_PROGRAM, copy / "mcg");
    put(copy / "data/rules.txt", "ours");
    EXPECT(rekit::write_manifest(copy.string(), {}, nullptr, &error));
    put(copy / "taxes.pdf", "the player's"), put(copy / "data/notes.txt", "the player's too"), put(copy / "install/MCX.EXE", "MZ");
    put(user / "mcg.cfg", "bugfixes = 1\n"), put(user / "data/savegame/A.sav", "progress"), put(user / "install/MCX.EXE", "MZ");
    const auto run = [&](const std::string& args, std::string* out) {
      out->clear();
      int code = -1;
      if (FILE* pipe = popen(("SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy '" + (copy / "mcg").string() + "' " + args + " 2>/dev/null").c_str(), "r")) {
        for (int c; (c = std::fgetc(pipe)) != EOF;) out->push_back(char(c));
        code = pclose(pipe);
      }
      return WIFEXITED(code) ? WEXITSTATUS(code) : -1;
    };
    const auto whole = [&] { return fs::exists(copy / "mcg") && read(copy / "data/rules.txt") == "ours" && read(user / "data/savegame/A.sav") == "progress" && fs::exists(user / "mcg.cfg"); };
    const std::string to = "--write-dir '" + user.string() + "'";
    std::string out;
    rekit::Status s;
    rekit::UpdateMessage m;
    EXPECT(run("--status " + to, &out) == 0 && rekit::parse_status(out, &s, &error) && s.uninstall == rekit::kServedUninstall);
    EXPECT(run("--uninstall --remove-saves " + to, &out) == 2 && rekit::parse_update_message(out, &m) && m.done && !m.ok && !m.why.empty() && whole());
    EXPECT(run(to + " --uninstall", &out) == 2 && out.empty() && whole());  // only as the first option

    const std::string file = L::releaseFile(rekit::InstallKind::kFolder);
    rekit::sdl::UpdateSource src = L::updateSource("mcg-v1.2.0", rekit::InstallKind::kFolder, file, user.string());
    src.target = copy.string(), src.marker = "mcg";
    const std::vector<std::string> args = saves ? std::vector<std::string>{"--remove-saves"} : std::vector<std::string>{};
    std::fflush(stdout);
    EXPECT(rekit::sdl::serve_uninstall(src, rekit::InstallKind::kFolder, user.string(), args) == 2 && whole());  // no launcher's record
    put(copy / rekit::kInstalledMark, "game=mcg\ntag=mcg-v1.2.0\nfile=x\nsha256=x\nfrom=github\n");
    EXPECT(rekit::sdl::serve_uninstall(src, rekit::InstallKind::kFolder, user.string(), args) == 0);
    for (const char* gone : {"mcg", "data/rules.txt", rekit::kFilesManifest, rekit::kInstalledMark}) EXPECT(!fs::exists(copy / gone));
    EXPECT(read(copy / "taxes.pdf") == "the player's" && read(copy / "data/notes.txt") == "the player's too" && fs::exists(copy / "install/MCX.EXE"));
    EXPECT(fs::exists(user / "install/MCX.EXE") && fs::exists(user / "mcg.cfg") == !saves && fs::exists(user / "data/savegame/A.sav") == !saves);
  }
}
#endif

#if !defined(_WIN32)  // Windows's own helper: the kit's tests, and a stand-in release's
namespace {
struct Stopped {};
}  // namespace

// MC1-458: the program in a plain folder with files of the player's, its update stopped before the program was swapped
// (the old version is put back) or after (the new one is finished), asked --status first thing.
TEST(launcher_a_stopped_update_is_mended_before_status_answers) {
  for (const bool swapped : {false, true}) {
    const fs::path d = scratch(swapped ? "launcher_stop_after" : "launcher_stop_before"), copy = d / "Downloads", user = d / "user";
    std::string error;
    const auto lay = [&](const fs::path& to, bool runs, const char* rules) {
      put(to / "mcg", "a program not run here");
      if (runs) fs::copy_file(MCG_PROGRAM, to / "mcg", fs::copy_options::overwrite_existing);
      put(to / "data/rules.txt", rules);
      EXPECT(rekit::write_manifest(to.string(), {}, nullptr, &error));
    };
    lay(copy, !swapped, "old rules");
    put(copy / "data/rules.txt", "the player's rules"), put(copy / "taxes.pdf", "the player's"), put(copy / "data/notes.txt", "the player's too");
    const fs::path fresh = rekit::stage_folder_update(copy.string(), &error);
    fs::create_directories(fresh);
    lay(fresh, swapped, "new rules");
    EXPECT(rekit::prepare_folder_update(copy.string(), "mcg", {"install"}, "", "", &error));
    if (!swapped)
      rekit::disk_step = [](const char*, const std::string& path) {
        if (fs::path(path).filename() == "mcg") throw Stopped{};
        return true;
      };
    try {
      rekit::swap_folder_update(copy.string(), &error);
    } catch (const Stopped&) {
    }
    rekit::disk_step = nullptr;
    EXPECT(read(copy / "data/rules.txt") == "new rules" && fs::file_size(copy / "mcg") == fs::file_size(MCG_PROGRAM));
    const std::string cmd = "SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy '" + (copy / "mcg").string() + "' --status --write-dir '" + user.string() + "' 2>/dev/null";
    std::string out;
    int code = -1;
    if (FILE* pipe = popen(cmd.c_str(), "r")) {
      for (int c; (c = std::fgetc(pipe)) != EOF;) out.push_back(char(c));
      code = pclose(pipe);
    }
    rekit::Status s;
    EXPECT(code == 0 && std::count(out.begin(), out.end(), '\n') == 1 && rekit::parse_status(out, &s, &error) && s.game == "mcg");
    EXPECT(read(copy / "data/rules.txt") == (swapped ? "new rules" : "the player's rules"));
    EXPECT(fs::exists(copy / "kept files/data/rules.txt") == swapped && (!swapped || read(copy / "kept files/data/rules.txt") == "the player's rules"));
    EXPECT(read(copy / "taxes.pdf") == "the player's" && read(copy / "data/notes.txt") == "the player's too");
    EXPECT(!fs::exists(copy / rekit::kUpdateStage) && !fs::exists(copy / rekit::kUpdateLock));
    EXPECT(read(user / rekit::kUpdateLogName).find(swapped ? "last steps done" : "put back") != std::string::npos);
  }
}
#endif

// The package carries rebuild-files.sha256 (tools/files_manifest.py writes the same record); CHECK MY FILES compares a
// copy with it.
TEST(launcher_the_files_record_finds_a_changed_file) {
  const fs::path d = scratch("launcher_files");
  put(d / "mcg", "program"), put(d / "data" / "a.bin", "alpha"), put(d / "data" / "b.bin", "beta");
  std::string error;
  EXPECT(rekit::write_manifest(d.string(), {}, nullptr, &error));
  rekit::FilesCheck c = rekit::check_files(d.string(), {}, nullptr);
  EXPECT(c.ok() && c.checked == 3);
  put(d / "data" / "a.bin", "changed");
  fs::remove(d / "data" / "b.bin");
  c = rekit::check_files(d.string(), {}, nullptr);
  EXPECT(!c.ok() && c.changed == std::vector<std::string>({"data/a.bin"}) && c.missing == std::vector<std::string>({"data/b.bin"}));
  fs::remove(d / rekit::kFilesManifest);
  EXPECT(!rekit::check_files(d.string(), {}, nullptr).has_manifest);
}
