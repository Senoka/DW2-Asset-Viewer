// Reading a person's own copy of the game: a disc image (.cue / .bin / .iso ...) or a disc in a drive, its folders (ISO 9660), the program
// SLUS_200.79 and the files packed in LINKDATA.BNS (disc_files.txt says where). Read-only. Part of maker.cpp.
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
struct Fault : std::runtime_error { using std::runtime_error::runtime_error; };

// A piece of a file; reading beyond its end is a Fault, never a crash.
struct Data {
    const uint8_t* p = nullptr;
    size_t n = 0;
    const uint8_t* span(size_t o, size_t bytes) const { if (o > n || bytes > n - o) throw Fault("a file of the game is shorter than expected"); return p + o; }
    template <class T> T get(size_t o) const { T v; std::memcpy(&v, span(o, sizeof(T)), sizeof(T)); return v; }
    uint8_t u8(size_t o) const { return *span(o, 1); }
    uint16_t u16(size_t o) const { return get<uint16_t>(o); }
    int16_t i16(size_t o) const { return get<int16_t>(o); }
    uint32_t u32(size_t o) const { return get<uint32_t>(o); }
    int32_t i32(size_t o) const { return get<int32_t>(o); }
    float f32(size_t o) const { return get<float>(o); }
    std::vector<float> floats(size_t o, size_t count) const { const uint8_t* q = span(o, count * 4); std::vector<float> v(count); if (count) std::memcpy(v.data(), q, count * 4); return v; }
    std::vector<uint16_t> words(size_t o, size_t count) const { const uint8_t* q = span(o, count * 2); std::vector<uint16_t> v(count); if (count) std::memcpy(v.data(), q, count * 2); return v; }
    Data part(size_t o, size_t bytes) const { return {span(o, bytes), bytes}; }
};
inline std::string upper(std::string s) { for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c))); return s; }

class Disc {
public:
    using Progress = std::function<void(double)>; // 0..1; may throw to stop

    void open(const fs::path& chosen)
    {
        std::error_code none;
        if (!fs::exists(chosen, none)) throw Fault("That file cannot be found.");
        const std::string name = upper(chosen.filename().u8string().empty() ? "" : reinterpret_cast<const char*>(chosen.filename().u8string().c_str())), kind = upper(chosen.extension().string());
        if (fs::is_directory(chosen, none)) { folder = chosen; return; }
        if (name == "SYSTEM.CNF" || name == "LINKDATA.BNS" || name.rfind("SLUS_", 0) == 0) { folder = chosen.parent_path(); return; } // a disc in a drive, or its files
        if (kind == ".CUE") { image(trackOf(chosen)); return; }
        image(chosen);
    }
    Bytes read(const std::string& name, const Progress& progress = {})
    {
        if (!folder.empty()) return plain(folder / fs::path(name), progress);
        const Entry e = find(name);
        Bytes out(e.bytes);
        constexpr uint32_t kMany = 512;
        Bytes raw(size_t(kMany) * sector);
        for (uint32_t at = 0, lba = e.lba; at < e.bytes;) {
            const uint32_t left = (e.bytes - at + 2047) / 2048, many = std::min(left, kMany);
            fetch(lba, many, raw);
            for (uint32_t i = 0; i < many && at < e.bytes; ++i) { const uint32_t n = std::min(2048u, e.bytes - at); std::memcpy(&out[at], &raw[size_t(i) * sector + skip], n); at += n; }
            lba += many;
            if (progress) progress(double(at) / e.bytes);
        }
        return out;
    }

private:
    struct Entry { uint32_t lba = 0, bytes = 0; };
    fs::path folder;
    std::ifstream file;
    uint64_t size = 0;
    uint32_t sector = 0, skip = 0;
    std::map<std::string, Entry> entries;

    static Bytes plain(const fs::path& path, const Progress& progress)
    {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in) throw Fault("This is not Dynasty Warriors 2: \"" + path.filename().string() + "\" is missing.");
        Bytes out(size_t(in.tellg()));
        in.seekg(0);
        for (size_t at = 0; at < out.size();) {
            const size_t n = std::min<size_t>(out.size() - at, 4 << 20);
            if (!in.read(reinterpret_cast<char*>(&out[at]), std::streamsize(n))) throw Fault("The disc could not be read to the end.");
            at += n;
            if (progress) progress(double(at) / double(out.size()));
        }
        return out;
    }
    // The first track of a .cue that holds data.
    static fs::path trackOf(const fs::path& cue)
    {
        std::ifstream in(cue);
        std::string line, last;
        while (std::getline(in, line)) {
            const std::string big = upper(line);
            if (big.find("FILE") != std::string::npos) {
                const size_t a = line.find('"'), b = line.rfind('"');
                if (a != std::string::npos && b > a) last = line.substr(a + 1, b - a - 1);
                else { std::istringstream words(line); std::string w; words >> w >> last; }
            } else if (big.find("TRACK") != std::string::npos && big.find("MODE") != std::string::npos && !last.empty()) break;
        }
        std::error_code none;
        const fs::path named = cue.parent_path() / fs::path(std::u8string(last.begin(), last.end())), beside = fs::path(cue).replace_extension(".bin");
        if (!last.empty() && fs::exists(named, none)) return named;
        if (fs::exists(beside, none)) return beside;
        throw Fault("The .cue file names \"" + last + "\", but that file is not beside it.");
    }
    void fetch(uint32_t lba, uint32_t many, Bytes& raw)
    {
        file.clear();
        file.seekg(std::streamoff(uint64_t(lba) * sector));
        if (!file.read(reinterpret_cast<char*>(raw.data()), std::streamsize(size_t(many) * sector))) {
            // the last sector of a file may be cut short: what matters is there
            if (file.gcount() < std::streamsize(size_t(many - 1) * sector + skip + 1)) throw Fault("The disc image could not be read to the end. Is the copy complete?");
        }
    }
    void image(const fs::path& path)
    {
        file.open(path, std::ios::binary | std::ios::ate);
        if (!file) throw Fault("That file could not be opened.");
        size = uint64_t(file.tellg());
        char head[16]{};
        file.seekg(0); file.read(head, 16);
        const auto begins = [&](const char* mark, size_t n) { return std::memcmp(head, mark, n) == 0; };
        if (begins("MComprHD", 8)) throw Fault("This is a compressed image (.chd). Please turn it into .cue/.bin first, with chdman (\"chdman extractcd\").");
        if (begins("CISO", 4) || begins("ZISO", 4)) throw Fault("This is a compressed image (.cso / .zso). Please turn it into an .iso first.");
        if (begins("PK\x03\x04", 4) || begins("7z\xBC\xAF", 4) || begins("Rar!", 4) || begins("\x1F\x8B", 2)) throw Fault("This is a packed file. Please unpack it first, then choose the disc image that was in it.");
        for (const auto& [length, at] : {std::pair{2048u, 0u}, {2352u, 24u}, {2352u, 16u}, {2336u, 8u}, {2448u, 24u}, {2448u, 16u}}) {
            char mark[6]{};
            file.clear();
            file.seekg(std::streamoff(uint64_t(16) * length + at)); file.read(mark, 6);
            if (file && std::memcmp(mark + 1, "CD001", 5) == 0) { sector = length; skip = at; break; }
        }
        if (!sector) throw Fault("This is not a disc image of the game. If your copy has several files, choose the .cue file or \"Track 1\".");
        Bytes raw(sector);
        fetch(16, 1, raw);
        const Data d{raw.data() + skip, 2048};
        list("", d.u32(156 + 2), d.u32(156 + 10), 0);
    }
    void list(const std::string& before, uint32_t lba, uint32_t bytes, int depth)
    {
        if (depth > 6 || bytes > (4u << 20)) return;
        const uint32_t many = (bytes + 2047) / 2048;
        for (uint32_t s = 0; s < many; ++s) {
            Bytes raw(sector);
            fetch(lba + s, 1, raw);
            const Data d{raw.data() + skip, 2048};
            for (size_t o = 0; o + 33 < 2048;) {
                const uint8_t length = d.u8(o);
                if (!length) break;
                const uint8_t letters = d.u8(o + 32);
                std::string name(reinterpret_cast<const char*>(d.span(o + 33, letters)), letters);
                if (const size_t cut = name.find(';'); cut != std::string::npos) name.resize(cut);
                const Entry e{d.u32(o + 2), d.u32(o + 10)};
                if (letters > 1 || name[0] > 1) { if (d.u8(o + 25) & 2) list(before + upper(name) + "/", e.lba, e.bytes, depth + 1); else entries[before + upper(name)] = e; }
                o += length;
            }
        }
    }
    Entry find(const std::string& name) const
    {
        const auto i = entries.find(upper(name));
        if (i == entries.end()) throw Fault("This disc is not Dynasty Warriors 2: \"" + name + "\" is missing.");
        return i->second;
    }
};

// The game's files in memory.
struct Game {
    Bytes elf, packed, scene;
    struct Segment { uint32_t from, bytes, at; };
    std::vector<Segment> segments;
    struct Place { uint64_t at; size_t bytes; };
    std::map<std::string, Place> files;

    void read(Disc& disc, const std::string& listOfFiles, const Disc::Progress& progress)
    {
        const Bytes start = disc.read("SYSTEM.CNF");
        const std::string cnf = upper(std::string(start.begin(), start.end()));
        if (cnf.find("SLUS_200.79") == std::string::npos) {
            const size_t a = cnf.find('\\'), b = cnf.find(';', a == std::string::npos ? 0 : a);
            const std::string code = a != std::string::npos && b != std::string::npos ? cnf.substr(a + 1, b - a - 1) : "unknown";
            throw Fault("This disc is " + code + ". The viewer knows only the American Dynasty Warriors 2 (SLUS_200.79).");
        }
        elf = disc.read("SLUS_200.79");
        const Data e{elf.data(), elf.size()};
        if (e.u32(0) != 0x464C457F) throw Fault("The game's program on this disc could not be read.");
        for (uint32_t i = 0, o = e.u32(0x1C); i < e.u16(0x2C); ++i, o += 32) if (e.u32(o) == 1) segments.push_back({e.u32(o + 8), e.u32(o + 16), e.u32(o + 4)});
        scene = disc.read("DATA/SCENE.SDF", [&](double part) { if (progress) progress(part * 0.16); });
        packed = disc.read("LINKDATA.BNS", [&](double part) { if (progress) progress(0.16 + part * 0.84); });
        std::istringstream lines(listOfFiles);
        for (std::string line; std::getline(lines, line);) {
            if (line.empty() || line[0] == '#') continue;
            const size_t gap = line.find(' '), plus = line.find('+');
            const uint32_t first = uint32_t(std::stoul(line.substr(0, gap), nullptr, 16));
            uint32_t at = first, many = 0;
            if (plus != std::string::npos && plus < gap) many = uint32_t(std::stoul(line.substr(plus + 1, gap - plus - 1), nullptr, 16));
            else { at = word(first); many = word(first + 4); }
            std::string name = line.substr(gap + 1);
            while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
            files[upper(name)] = {uint64_t(at) * 2048, size_t(many) * 2048};
        }
    }
    Data program(uint32_t address, size_t bytes) const
    {
        for (const Segment& s : segments) if (address >= s.from && address < s.from + s.bytes) return Data{elf.data(), elf.size()}.part(size_t(s.at) + address - s.from, bytes);
        throw Fault("the game's program is not the one expected");
    }
    uint32_t word(uint32_t address) const { return program(address, 4).u32(0); }
    float number(uint32_t address) const { return program(address, 4).f32(0); }
    bool has(const std::string& name) const { return files.count(upper(name)) > 0; }
    Data file(const std::string& name) const
    {
        const auto i = files.find(upper(name));
        if (i == files.end()) throw Fault("no such file: " + name);
        return Data{packed.data(), packed.size()}.part(size_t(i->second.at), i->second.bytes);
    }
};
