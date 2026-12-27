// What the viewer asks of Windows when it extracts: folders, the Explorer, and the person's own Blender (outside.cpp).
#pragma once
#include <atomic>
#include <filesystem>
#include <string>

std::filesystem::path extractFolder();                               // where extracted files go: the folder chosen last, else "DW2 Asset Viewer" in Documents
std::string shownFolder(const std::filesystem::path& folder);        // to be read by people: "Documents\..." instead of the whole path
std::filesystem::path chooseFolder(void* window, const std::filesystem::path& begin); // asks; empty: nothing chosen. The choice is kept
void showInExplorer(const std::filesystem::path& what);              // opens a folder, or the folder of a file with the file marked
std::filesystem::path blender();                                     // the Blender on this PC; empty: none
// Lets it turn a .glb into a .blend, unseen. False: it did not work, or `stop` was set.
bool blendFrom(const std::filesystem::path& blender, const std::filesystem::path& glb, const std::filesystem::path& blend, const std::atomic<bool>& stop);
