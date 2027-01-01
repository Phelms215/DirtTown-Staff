#include "crew.h"
#include <algorithm>
#include <cmath>

namespace work {
double Pace(int skill) { return .55 + .09 * std::clamp(skill, 1, BEST); }
double Training(const Person& p) { return p.skill >= BEST ? 0 : 400. * p.skill * p.skill; }
static uint32_t Mix(uint32_t h) { h ^= h >> 16; h *= 0x7feb352dU; h ^= h >> 15; h *= 0x846ca68bU; return h ^ h >> 16; }
static uint32_t Hash(const std::string& s) { uint32_t h = 2166136261u; for (const char c : s) h = (h ^ (uint8_t)c) * 16777619u; return h; }
const std::vector<Person>& Crew::Asking() {
    static const char* const FIRST[] = { "Alex", "Sam", "Robin", "Casey", "Jordan", "Morgan", "Riley", "Quinn", "Jamie", "Taylor", "Avery", "Drew", "Frankie", "Harper", "Jesse", "Kerry", "Lee", "Marley", "Parker", "Reese", "Rowan", "Sasha", "Skyler", "Terry" };
    static const char* const LAST[] = { "Abbott", "Becker", "Castillo", "Dunn", "Ellis", "Foster", "Gravelle", "Hayes", "Ibarra", "Jensen", "Kowalski", "Lang", "Mercer", "Novak", "Ortega", "Pike", "Quarry", "Rhodes", "Stone", "Trenchard", "Underhill", "Vance", "Walsh", "Young" };
    const int today = (int)(hour / SHIFT);
    if (today == day) return asking;
    day = today; asking.clear(); gone.clear();
    const uint32_t base = Mix(Hash(mark) + (uint32_t)today * 7919u);
    for (uint32_t i = 0; i < 4; i++) {
        const uint32_t a = Mix(base + i * 31), b = Mix(a + 1), c = Mix(a + 2), d = Mix(a + 3);
        Person p;
        p.id = 0x80000000u | (a & 0x7fffffffu);                    // until they are hired
        p.name = std::string(FIRST[a % std::size(FIRST)]) + " " + LAST[b % std::size(LAST)];
        p.skill = 1 + (int)(c % 100 < 45 ? 0 : c % 100 < 75 ? 1 : c % 100 < 92 ? 2 : 3);
        p.wage = 16 + 5 * p.skill + (double)(d % 5);
        if (std::none_of(asking.begin(), asking.end(), [&](const Person& o) { return o.name == p.name || o.id == p.id; })) asking.push_back(p);
    }
    return asking;
}
const Person* Crew::Find(uint32_t id) const { for (const Person& p : hired) if (p.id == id) return &p; return nullptr; }
Person* Crew::Get(uint32_t id) { for (Person& p : hired) if (p.id == id) return &p; return nullptr; }
bool Crew::Hire(uint32_t id) {
    Asking();
    const auto i = std::find_if(asking.begin(), asking.end(), [&](const Person& p) { return p.id == id; });
    if (i == asking.end()) return false;
    Person p = *i;
    p.id = next++;
    hired.push_back(p); gone.push_back(p.name); asking.erase(i);
    return true;
}
bool Crew::Fire(uint32_t id) { return std::erase_if(hired, [&](const Person& p) { return p.id == id; }) > 0; }
bool Crew::Train(uint32_t id, const Pay& pay) {
    Person* p = Get(id);
    if (!p || p->learns > 0 || p->skill >= BEST) return false;
    if (!pay("staff." + mark + ".training." + std::to_string(steps), Training(*p), "Training for " + p->name)) return false;
    steps++; p->learns = TRAINS;
    return true;
}
double Crew::Owed() const { double d = 0; for (const Person& p : hired) d += std::max(0., p.worked - p.paid) * p.wage; return d; }
std::vector<Crew::News> Crew::Pass(double hours, const std::function<bool(uint32_t)>& busy, const Pay& pay) {
    std::vector<News> news;
    if (!(hours > 0) || hours > 1) return news;                    // the game stood still, or its clock jumped
    hour += hours;
    for (Person& p : hired) {
        if (p.learns > 0) {
            p.learns -= hours;
            if (p.learns <= 0) { p.learns = 0; p.skill = std::min(BEST, p.skill + 1); p.wage = std::round(p.wage * 1.12); news.push_back({ News::LEARNED, p }); }
            continue;
        }
        if (busy(p.id)) p.worked += hours;
        const double due = std::floor(p.worked + 1e-9) - p.paid;    // whole hours only
        if (due < 1 || p.worked - p.paid < 1 + p.missed) continue;  // one that was not paid is asked for again an hour later, with the next
        const std::string id = "staff." + mark + ".wage." + std::to_string(p.id) + "." + std::to_string((long long)std::llround(p.paid)) + "-" + std::to_string((long long)std::llround(p.paid + due));
        if (pay(id, due * p.wage, "Wages, " + p.name)) { p.paid += due; p.missed = 0; continue; }
        p.missed++;
        news.push_back({ p.missed >= 4 ? News::QUIT : News::UNPAID, p });
    }
    std::erase_if(hired, [](const Person& p) { return p.missed >= 4; });
    return news;
}
base::Data Crew::Save() const {
    base::Data d; d.top = top;
    base::Array names;
    for (const std::string& n : gone) names.push_back(n);
    d.top.Set("format", std::max(1., top.Number("format", 1))).Set("mark", mark).Set("hour", hour).Set("next", (double)next).Set("trainings", steps).Set("day", day).Set("hired_today", names);
    for (const Person& p : hired) d.Add("person").Set("id", (double)p.id).Set("name", p.name).Set("skill", p.skill).Set("wage", p.wage).Set("worked", p.worked).Set("paid", p.paid).Set("learns", p.learns).Set("missed", p.missed);
    rest.Add(&d); return d;
}
void Crew::Load(base::Data d) {
    static const std::vector<base::RowKind> ROWS = { { "person", "id", "", "id name skill wage worked paid learns missed", "" } };
    *this = {}; rest.Open(&d, ROWS, nullptr); top = d.top;
    mark = d.top.Text("mark"); hour = std::max(0., d.top.Number("hour")); steps = (int)std::clamp(d.top.Number("trainings"), 0., 1e6); next = (uint32_t)std::clamp(d.top.Number("next", 1), 1., 1e9);
    for (const base::Table* t : d.All("person")) {
        Person p;
        p.id = (uint32_t)std::clamp(t->Number("id"), 0., 1e9); p.name = t->Text("name"); p.skill = (int)std::clamp(t->Number("skill", 1), 1., (double)BEST); p.wage = std::clamp(t->Number("wage", 20), 0., 10000.);
        p.worked = std::max(0., t->Number("worked")); p.paid = std::clamp(t->Number("paid"), 0., p.worked); p.learns = std::clamp(t->Number("learns"), 0., 100.); p.missed = (int)std::clamp(t->Number("missed"), 0., 3.);
        if (!p.id || p.name.empty() || Find(p.id)) { next = std::max(next, p.id + 1); rest.Hold({ "person", true, *t }); continue; }
        next = std::max(next, p.id + 1); hired.push_back(p);
    }
    const std::vector<std::string> names = d.top.Texts("hired_today");
    Asking();
    if ((int)d.top.Number("day", -1) == day) { gone = names; std::erase_if(asking, [&](const Person& p) { return std::find(gone.begin(), gone.end(), p.name) != gone.end(); }); }
}
}
