#include "keep.h"
#include "base/file.h"
#include "base/store.h"
#include "core.h"
#include "depot.h"
#include "game/game.h"
#include "hr.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>

using namespace core;
namespace keep {
namespace fs = std::filesystem;
static base::Store& store = *new base::Store("the trucks");

// ---- files are written on a thread of their own: they must not hold up the game
static struct Writer {
    std::mutex lock;
    std::condition_variable news;
    std::deque<base::Store::Job> jobs;
    bool started = false, busy = false;
    void Run() {
        std::unique_lock<std::mutex> l(lock);
        for (;;) {
            news.wait(l, [&] { return !jobs.empty(); });
            const base::Store::Job job = std::move(jobs.front());
            jobs.pop_front();
            busy = true;
            l.unlock();
            job();
            l.lock();
            busy = false;
            news.notify_all();
        }
    }
    void Add(base::Store::Job job) {
        const std::lock_guard<std::mutex> l(lock);
        if (!started) { started = true; std::thread([this] { Run(); }).detach(); }
        jobs.push_back(std::move(job));
        news.notify_all();
    }
    void Wait() {
        std::unique_lock<std::mutex> l(lock);
        news.wait(l, [&] { return jobs.empty() && !busy; });
    }
}& writer = *new Writer;                                           // never taken down: the thread may outlive everything else

// ---- where our files are: <the player's folder>/staff
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static std::string Profile() {                                     // while no save names it: the one played in last
    std::error_code e;
    wchar_t roaming[MAX_PATH] = L"";
    GetEnvironmentVariableW(L"APPDATA", roaming, MAX_PATH);
    std::string best;
    fs::file_time_type last{};
    if (!*roaming) return best;
    for (const auto& d : fs::directory_iterator(fs::path(roaming) / "Dirt Town", e)) {
        const std::string n = S(d.path().filename());
        if (std::error_code no; !d.is_directory(no) || n.empty() || n.find_first_not_of("0123456789") != std::string::npos) continue;
        std::error_code no;
        const auto t = fs::last_write_time(d.path(), no);
        if (best.empty() || t > last) { last = t; best = S(d.path() / MOD); }
    }
    return best;
}

// ---- the crew
static std::string home, firm, crew_from;                          // firm: the company being played. crew_from: the file of the crew that is loaded
static bool crew_bad = false;                                      // its file is there and cannot be read: it is left alone
static std::atomic<bool> crew_failed{ false };
static std::string CrewFile() { return home + "/crew" + (firm.empty() ? "" : "_" + firm) + ".toml"; }      // each company has its own people
void CrewChanged() {
    if (home.empty() || crew_bad || crew_from != CrewFile()) return;
    writer.Add([file = CrewFile(), text = base::Write(hr::Save())] { std::string why; crew_failed = !base::SaveSafely(file, text, &why); });
}
static void ReadCrew() {
    firm = Carries() && eco->Company ? eco->Company() : "";
    if (home.empty() || crew_from == CrewFile()) return;
    writer.Wait();
    std::string text, from, why;
    base::Data d;
    crew_from = CrewFile();
    std::error_code e;
    const bool there = fs::exists(P(CrewFile()), e), read = base::LoadSafely(CrewFile(), &text, &from) && base::Parse(text, &d, &why);
    crew_bad = there && !read;
    if (crew_bad) { ml->Log(MOD, "the file of your crew cannot be read, and is left as it is: %s", why.c_str()); ml->Toast("Your crew could not be read. mods/modloader.log says why"); }
    hr::Load(d);
    CrewChanged();
}

void Join() {
    store.later = [](base::Store::Job job) { writer.Add(std::move(job)); };
    store.wait = [] { writer.Wait(); };
}
static bool open = false;
static std::string was;                                            // as it was written last
void Open(uintptr_t site) {
    char file[1024] = "", save[1024] = "", title[256] = "";
    if (!game::SiteFiles(site, file, save, title, sizeof file, sizeof save, sizeof title)) return;
    home = *save ? S(P(save).parent_path().parent_path() / MOD) : Profile();
    if (home.empty()) ml->Log(MOD, "the player's folder was not found: flags and crew are not saved");
    ReadCrew();
    std::string map = S(P(file).stem());
    depot::Restore(store.Open(home, map, save));
    open = true; was.clear();
}
static void Put() {
    base::Data d = depot::Save();
    if (std::string text = base::Write(d); text != was) { was = std::move(text); store.Put(std::move(d)); }
}
void Tick(uintptr_t site) {
    if (!open || ticks < 300) return;                              // what was there is looked for first
    if (ticks % 120 == 0) { ReadCrew(); Put(); }
    char file[1024] = "", save[1024] = "", title[256] = "";
    if (ticks % 15 == 0 && game::SiteFiles(site, file, save, title, sizeof file, sizeof save, sizeof title) && store.Saved(save)) store.Mark(save, depot::Save());
    if (ticks % 300 == 0) { store.Again(); if (crew_failed) CrewChanged(); }
    if (const std::string trouble = store.Trouble(); !trouble.empty()) { ml->Log(MOD, "%s", trouble.c_str()); ml->Toast("The flags and drivers could not be saved"); }
}
void Close() {
    if (open) Put();
    open = false;
    store.Close();
}
}
