#include "outside.h"
#include "maker.h"

#include <fstream>
#include <vector>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

namespace fs = std::filesystem;

namespace {
fs::path documents()
{
    PWSTR p = nullptr;
    const fs::path r = SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &p)) ? fs::path(p) : fs::path();
    CoTaskMemFree(p);
    return r;
}
fs::path variable(const wchar_t* name)
{
    std::wstring v(32768, L'\0');
    v.resize(GetEnvironmentVariableW(name, v.data(), DWORD(v.size())));
    return fs::path(v);
}
fs::path choiceFile() { return keepFolder() / "extract folder.txt"; }
std::string utf8(const fs::path& p) { const std::u8string s = p.u8string(); return {s.begin(), s.end()}; }
} // namespace

fs::path extractFolder()
{
    if (const fs::path test = variable(L"DW2_VIEWER_OUT"); !test.empty()) return test; // (tests)
    std::error_code none;
    std::ifstream in(choiceFile(), std::ios::binary);
    std::string line;
    if (std::getline(in, line) && !line.empty()) if (const fs::path p(std::u8string(line.begin(), line.end())); fs::is_directory(p, none)) return p;
    const fs::path d = documents();
    return (d.empty() ? programFolder() : d) / "DW2 Asset Viewer";
}
std::string shownFolder(const fs::path& folder)
{
    const fs::path d = documents();
    if (!d.empty()) if (const fs::path r = folder.lexically_relative(d); !r.empty() && *r.begin() != "..") return r == "." ? "Documents" : "Documents\\" + utf8(r);
    return utf8(folder);
}
fs::path chooseFolder(void* window, const fs::path& begin)
{
    fs::path out;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog* ask = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&ask)))) {
        DWORD how = 0;
        ask->GetOptions(&how);
        ask->SetOptions(how | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
        ask->SetTitle(L"Where should extracted files go?");
        IShellItem* item = nullptr;
        std::error_code none;
        if (fs::is_directory(begin, none) && SUCCEEDED(SHCreateItemFromParsingName(begin.c_str(), nullptr, IID_PPV_ARGS(&item)))) { ask->SetFolder(item); item->Release(); item = nullptr; }
        if (SUCCEEDED(ask->Show(static_cast<HWND>(window))) && SUCCEEDED(ask->GetResult(&item))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p))) out = p;
            CoTaskMemFree(p); item->Release();
        }
        ask->Release();
    }
    if (SUCCEEDED(com)) CoUninitialize();
    if (!out.empty()) {
        std::error_code none;
        fs::create_directories(keepFolder(), none);
        std::ofstream(choiceFile(), std::ios::binary) << utf8(out) << "\n";
    }
    return out;
}
void showInExplorer(const fs::path& what)
{
    std::error_code none;
    if (fs::is_directory(what, none)) { ShellExecuteW(nullptr, L"open", what.c_str(), nullptr, nullptr, SW_SHOWNORMAL); return; }
    const std::wstring words = L"/select,\"" + what.wstring() + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", words.c_str(), nullptr, SW_SHOWNORMAL);
}
fs::path blender()
{
    if (variable(L"DW2_VIEWER_BLENDER") == L"none") return {}; // (tests: a PC without it)
    std::error_code none;
    std::vector<fs::path> places;
    wchar_t name[2048]{};
    DWORD n = DWORD(std::size(name));
    if (SUCCEEDED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, L".blend", nullptr, name, &n))) places.push_back(fs::path(name).parent_path());
    for (const wchar_t* base : {L"ProgramFiles", L"ProgramW6432"}) {
        std::vector<fs::path> found;
        for (fs::directory_iterator i(variable(base) / "Blender Foundation", none), end; !none && i != end; i.increment(none)) found.push_back(i->path());
        places.insert(places.end(), found.rbegin(), found.rend()); // (the newest first)
    }
    places.push_back(variable(L"ProgramFiles(x86)") / "Steam" / "steamapps" / "common" / "Blender");
    for (const fs::path& p : places) if (fs::is_regular_file(p / "blender.exe", none)) return p / "blender.exe";
    return {};
}
bool blendFrom(const fs::path& blender, const fs::path& glb, const fs::path& blend, const std::atomic<bool>& stop)
{
    // 60 pictures a second before the moves are read, so that every key falls on a whole one.
    std::wstring line = L"\"" + blender.wstring() + L"\" -b --factory-startup -noaudio --python-exit-code 3 --python-expr \"import bpy,sys; a=sys.argv[sys.argv.index('--')+1:]; "
        L"bpy.ops.wm.read_factory_settings(use_empty=True); s=bpy.context.scene; s.render.fps=60; bpy.ops.import_scene.gltf(filepath=a[0]); s.frame_start=0; "
        L"s.frame_end=max([1]+[int(x.frame_range[1]) for x in bpy.data.actions]); s.frame_set(0); bpy.ops.file.pack_all(); bpy.ops.wm.save_as_mainfile(filepath=a[1])\" -- \"" + glb.wstring() + L"\" \"" + blend.wstring() + L"\"";
    STARTUPINFOW how{};
    how.cb = sizeof(how); how.dwFlags = STARTF_USESHOWWINDOW; how.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION run{};
    if (!CreateProcessW(blender.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, glb.parent_path().c_str(), &how, &run)) return false;
    DWORD code = 1;
    while (WaitForSingleObject(run.hProcess, 100) == WAIT_TIMEOUT) if (stop) { TerminateProcess(run.hProcess, 1); WaitForSingleObject(run.hProcess, 5000); break; }
    GetExitCodeProcess(run.hProcess, &code);
    CloseHandle(run.hThread); CloseHandle(run.hProcess);
    std::error_code none;
    return code == 0 && !stop && fs::exists(blend, none);
}
