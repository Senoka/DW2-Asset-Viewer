// Makes the viewer's files from a person's own copy of the game (maker.h). The readers: disc.h, formats.h; the files: stagefile.h, libraryfile.h.
#include "maker.h"
#include "libraryfile.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h> // (last: it takes names like "far")
#include <commdlg.h>

namespace {
constexpr const char* kMade = "made by viewer 2"; // another number: everything is made anew
struct Stopped {};
}

void Maker::begin(const fs::path& disc, const fs::path& out)
{
    stop();
    { const std::lock_guard lock(guard); problem.clear(); step = "Opening the disc"; }
    done = 0; left = 0; stopping = false; running = true;
    worker = std::thread([this, disc, out] { make(disc, out); });
}
void Maker::stop()
{
    stopping = true;
    if (worker.joinable()) worker.join();
    running = false;
}
void Maker::make(fs::path chosen, fs::path out)
{
    const auto fail = [&](const std::string& s) { const std::lock_guard lock(guard); problem = s; };
    std::error_code none;
    bool begun = false;
    try {
        Game game;
        {
            Disc disc;
            disc.open(chosen);
            say("Reading the disc");
            game.read(disc, kDiscFiles, [&](double part) { if (stopping) throw Stopped(); done = float(part * 0.4); });
        }
        begun = true;
        fs::create_directories(out / "stages", none);
        if (none) throw Fault("The folder for the files could not be made (%LOCALAPPDATA%\\DW2 Asset Viewer).");
        fs::remove(out / "made.txt", none);
        say("Making the stages and models");
        // The stages side by side; the rest beside them. Not more than four at once: each needs some memory.
        std::array<std::atomic<float>, 9> parts{};
        std::atomic<int> next{0};
        std::string first;
        bool stopped = false;
        const auto tell = [&](size_t which, double part) {
            if (stopping) throw Stopped();
            parts[which] = float(part);
            float sum = 0;
            for (const auto& p : parts) sum += p;
            done = 0.4f + 0.58f * sum / 9;
        };
        const auto work = [&] {
            for (int job; (job = next++) < 9;) {
                try {
                    tell(size_t(job), 0);
                    if (job == 0) { LibraryMaker l(game, [&](double part) { tell(0, part); }); l.write(out / "library.dat"); left = l.left; }
                    else StageMaker(game, job - 1).write(out / "stages" / (std::to_string(job) + ".stage"));
                    tell(size_t(job), 1);
                } catch (const Stopped&) { const std::lock_guard lock(guard); stopped = true; next = 9; }
                catch (const std::bad_alloc&) { const std::lock_guard lock(guard); first = "There is not enough free memory."; next = 9; }
                catch (const std::exception& e) { const std::lock_guard lock(guard); if (first.empty()) first = e.what(); next = 9; }
            }
        };
        std::vector<std::thread> team;
        for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency(), 1u, 4u); ++i) team.emplace_back(work);
        work();
        for (std::thread& t : team) t.join();
        if (stopped) throw Stopped();
        if (!first.empty()) throw Fault(first);
        std::ofstream(out / "made.txt") << kMade << "\n";
        done = 1;
    } catch (const Stopped&) { fail("Stopped."); }
    catch (const std::bad_alloc&) { fail("There is not enough free memory."); }
    catch (const Fault& e) { std::string s = e.what(); if (!s.empty() && std::islower(static_cast<unsigned char>(s[0]))) s = "This copy of the game could not be read: " + s + "."; fail(s); }
    catch (const std::exception& e) { fail(std::string("Something went wrong: ") + e.what()); }
    if (begun && !fault().empty()) forget(out); // (nothing half made stays)
    running = false;
}

void forget(const fs::path& folder)
{
    std::error_code none;
    fs::remove(folder / "made.txt", none); fs::remove(folder / "library.dat", none);
    for (int i = 1; i <= 8; ++i) for (const char* kind : {".stage", ".png"}) fs::remove(folder / "stages" / (std::to_string(i) + kind), none);
    fs::remove(folder / "stages", none); fs::remove(folder, none); // (only when nothing else is in them)
}
fs::path chooseDisc(void* window)
{
    wchar_t name[4096]{};
    OPENFILENAMEW ask{};
    ask.lStructSize = sizeof(ask);
    ask.hwndOwner = static_cast<HWND>(window);
    ask.lpstrFilter = L"Disc of the game (*.cue, *.bin, *.iso, *.img, *.mdf, SYSTEM.CNF)\0*.cue;*.bin;*.iso;*.img;*.mdf;SYSTEM.CNF\0All files\0*.*\0";
    ask.lpstrFile = name;
    ask.nMaxFile = DWORD(std::size(name));
    ask.lpstrTitle = L"Choose your copy of Dynasty Warriors 2 (USA, PlayStation 2)";
    ask.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_EXPLORER;
    return GetOpenFileNameW(&ask) ? fs::path(name) : fs::path();
}
fs::path programFolder()
{
    std::wstring name(32768, L'\0');
    name.resize(GetModuleFileNameW(nullptr, name.data(), DWORD(name.size())));
    return fs::path(name).parent_path();
}
fs::path keepFolder()
{
    std::wstring base(32768, L'\0');
    base.resize(GetEnvironmentVariableW(L"DW2_VIEWER_KEEP", base.data(), DWORD(base.size()))); // (tests)
    if (!base.empty()) return fs::path(base);
    base.assign(32768, L'\0');
    base.resize(GetEnvironmentVariableW(L"LOCALAPPDATA", base.data(), DWORD(base.size())));
    return base.empty() ? programFolder() / "DW2 Asset Viewer files" : fs::path(base) / "DW2 Asset Viewer";
}
bool keptReady(const fs::path& folder)
{
    std::ifstream in(folder / "made.txt");
    std::string line;
    if (!std::getline(in, line) || line != kMade) return false;
    std::error_code none;
    for (int i = 1; i <= 8; ++i) if (!fs::exists(folder / "stages" / (std::to_string(i) + ".stage"), none)) return false;
    return fs::exists(folder / "library.dat", none);
}
