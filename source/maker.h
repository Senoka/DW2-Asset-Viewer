// Makes the viewer's files (library.dat, stages/1..8.stage) from a person's own copy of the game, so that the program itself holds nothing of it.
#pragma once
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

class Maker {
public:
    ~Maker() { stop(); }
    // Begins in the background. `disc`: a disc image or a file on the disc; `out`: the folder for the files.
    void begin(const std::filesystem::path& disc, const std::filesystem::path& out);
    void stop();
    bool working() const { return running; }
    float part() const { return done; }                                // 0..1
    std::string doing() { const std::lock_guard lock(guard); return step; }
    std::string fault() { const std::lock_guard lock(guard); return problem; }
    int left = 0;                                                       // things that could not be read (a changed copy of the game)

private:
    std::thread worker;
    std::mutex guard;
    std::atomic<bool> running{false}, stopping{false};
    std::atomic<float> done{0};
    std::string step, problem;
    void say(const std::string& s) { const std::lock_guard lock(guard); step = s; }
    void make(std::filesystem::path disc, std::filesystem::path out);
};

std::filesystem::path chooseDisc(void* window);        // asks for the disc image; empty: nothing chosen
std::filesystem::path programFolder();
std::filesystem::path keepFolder();                    // where the files made from the disc are kept for this person
bool keptReady(const std::filesystem::path& folder);   // are all the files there, made by this version?
void forget(const std::filesystem::path& folder);      // deletes the files made from the disc, and only those
