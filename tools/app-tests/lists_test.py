"""Song search and playlists (src/song_search.cpp, src/playlists.cpp), on a PC."""
import os
import subprocess
import sys
import tempfile

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "src")
MAIN = r'''
#include "favorite_songs.h"
#include "playlists.h"
#include "save_file.h"
#include "song_search.h"
#include "track_finder.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
static int bad = 0;
static void expect(const char *what, bool good) { printf("%s %s\n", good ? "ok " : "BAD", what); bad += !good; }
bool TrackFinder::naturalLess(const std::string &a, const std::string &b) { return a < b; }
bool replaceFile(const std::string &part, const std::string &file) {
    std::remove(file.c_str());
    return std::rename(part.c_str(), file.c_str()) == 0;
}
int main(int, char **argv) {
    SongSearch s;
    const char *songs[][3] = {{"Don't Stop Believin'", "Journey", "Escape"}, {"Back In Black", "AC/DC", "Back In Black"},
        {"Caf\u00e9 del Mar", "Energy 52", "Trance"}, {"Black", "Pearl Jam", "Ten"}, {"The Boxer", "Simon & Garfunkel", "Bridge"},
        {"Jump", "Van Halen", "1984"}, {"\u041a\u0430\u0442\u044e\u0448\u0430", "Choir", "Songs"}, {"Paint It Black", "Rolling Stones", "Hits"},
        {"Stra\u00dfe", "Bj\u00f6rk", "\u00d8resund"}, {"", "", ""}};
    for (auto &x : songs) s.add(x[0], x[1], x[2]);
    const auto first = [&](const char *q) { const auto r = s.find(q); return r.empty() ? -1 : r[0]; };
    expect("apostrophes do not matter", first("dont stop") == 0 && first("Don\u2019t") == 0);
    expect("accents do not matter", first("cafe") == 2 && first("bjork") == 8 && first("strasse") == 8 && first("oresund") == 8);
    expect("spaces and signs in names", first("acdc") == 1 && first("ac dc") == 1 && first("simon and gar") == 4 && first("simon &") == 4);
    expect("a title that starts so comes first", s.find("black") == std::vector<int>({3, 1, 7}));
    expect("words from title and artist together", s.find("jump van") == std::vector<int>({5}));
    expect("album", first("1984") == 5);
    expect("other alphabets", first("\u041a\u0430\u0442") == 6);
    expect("nothing typed, nothing found", s.find("").empty() && s.find("  '").empty() && s.find("zzz").empty());
    expect("broken text is no trouble", SongSearch::fold("\xC3") .size() <= 2 && s.find("\xF0\x9F").empty());
    SongSearch many;
    for (int i = 0; i < 10000; i++) many.add("Song number " + std::to_string(i), "Artist " + std::to_string(i % 700), "Album " + std::to_string(i % 900));
    const auto t = std::chrono::steady_clock::now();
    const size_t n = many.find("number 7").size();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
    printf("    10,000 songs, %zu found in %.1f ms\n", n, ms);
    expect("fast enough for every key press", n > 1000 && ms < 60);

    const std::string folder = std::string(argv[1]) + "/playlists";
    Playlists p(folder);
    p.load();
    expect("no folder yet", p.all().empty());
    const int road = p.create("Road Trip"), gym = p.create(" Gym. ");
    expect("made, sorted by name", road == 0 && gym == 0 && p.all().size() == 2 && p.all()[0].name == "Gym" && p.all()[1].name == "Road Trip");
    expect("a taken or empty name is refused", p.create("road trip") == -1 && p.create(" . ") == -1);
    expect("names safe as files", Playlists::cleanName("../a/b") == "a b" && Playlists::cleanName(std::string(60, 'x')).size() == 40);
    expect("a song goes in and out", p.toggle(1, "/data/Music/a.mp3") && p.has(1, "/data/Music/a.mp3") && !p.has(0, "/data/Music/a.mp3") &&
           p.toggle(1, "/mnt/usb0/b.mp3") && p.has(1, "/mnt/usb3/b.mp3") && !p.toggle(1, "/data/Music/a.mp3") && p.toggle(1, "/data/Music/a.mp3"));
    Playlists again(folder);
    again.load();
    expect("saved, in the order added", again.all().size() == 2 && again.all()[1].songs == std::vector<std::string>({"/mnt/usb/b.mp3", "/data/Music/a.mp3"}));
    expect("renamed", again.rename(1, "Drive") && again.all()[0].name == "Drive" && again.all()[0].songs.size() == 2 && !again.rename(0, "gym") && again.rename(0, "DRIVE"));
    { std::ofstream(folder + "/Mine.M3U", std::ios::binary) << "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:1,x\r\n/data/Music/c.mp3\r\nrelative.mp3\r\n"; }
    again.load();
    int mine = -1;
    for (size_t i = 0; i < again.all().size(); i++) if (again.all()[i].name == "Mine") mine = (int) i;
    expect("a list from a computer is read", mine >= 0 && again.all()[(size_t) mine].songs == std::vector<std::string>({"/data/Music/c.mp3", "relative.mp3"}));
    expect("deleted", again.remove(mine) && again.all().size() == 2 && !std::ifstream(folder + "/Mine.M3U"));
    puts(bad ? "PROBLEMS" : "ALL FINE");
    return bad;
}
'''


def main():
    with tempfile.TemporaryDirectory() as d:
        cpp, exe = os.path.join(d, "t.cpp"), os.path.join(d, "t.exe")
        with open(cpp, "w", encoding="utf-8") as f:
            f.write(MAIN)
        shim = os.path.join(d, "shim.h")
        with open(shim, "w") as f:
            f.write("#include <string>\n#include <sys/stat.h>\n#ifdef _WIN32\n#include <direct.h>\ninline int mkdir(const char *p, int) { return _mkdir(p); }\n#endif\n")
        done = subprocess.run(["g++", "-std=c++20", "-O2", "-Wall", "-static", "-include", shim, "-I", SRC, cpp,
                               os.path.join(SRC, "song_search.cpp"), os.path.join(SRC, "playlists.cpp"),
                               os.path.join(SRC, "favorite_songs.cpp"), "-o", exe], capture_output=True, text=True)
        if done.returncode:
            sys.exit(done.stderr[-3000:])
        return subprocess.run([exe, d]).returncode


if __name__ == "__main__":
    sys.exit(main())
