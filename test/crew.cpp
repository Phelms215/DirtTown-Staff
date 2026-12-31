#include "../src/work/crew.h"
#include "check.h"
#include <map>
#include <set>
using namespace work;
int main() {
    Crew c; c.mark = "abc"; const auto first = c.Asking(); CHECK(first.size() >= 3); CHECK(c.Asking().size() == first.size());
    std::set<std::string> paid; double money = 1e5, spent = 0; const auto pay = [&](const std::string& id, double d, const std::string&) { if (money < d || !paid.insert(id).second) return false; money -= d; spent += d; return true; };
    CHECK(c.Hire(first[0].id)); CHECK(!c.Hire(first[0].id)); CHECK(c.Hired().size() == 1); const uint32_t id = c.Hired()[0].id; const double wage = c.Hired()[0].wage;
    const auto idle = [](uint32_t) { return false; }; const auto busy = [](uint32_t) { return true; };
    for (int i = 0; i < 100; i++) c.Pass(.05, idle, pay); CHECK(spent == 0); NEAR(c.hour, 5, 1e-9);
    for (int i = 0; i < 61; i++) c.Pass(.05, busy, pay); NEAR(spent, 3 * wage, 1e-6); NEAR(c.Owed(), .05 * wage, 1e-6);
    { Crew d; std::string why; base::Data x; CHECK(base::Parse(base::Write(c.Save()), &x, &why)); d.Load(x); CHECK(d.Hired().size() == 1); CHECK(d.Asking().size() == c.Asking().size()); NEAR(d.hour, c.hour, 1e-9); CHECK(base::Write(d.Save()) == base::Write(c.Save()));
      const double was = spent; d.Pass(.5, busy, pay); CHECK(spent == was); }
    // training: paid once, takes four hours, no wages meanwhile
    const int skill = c.Find(id)->skill; const double cost = Training(*c.Find(id)), was = spent; CHECK(c.Train(id, pay)); CHECK(!c.Train(id, pay)); NEAR(spent - was, cost, 1e-6); int learned = 0; for (int i = 0; i < 81; i++) for (const auto& n : c.Pass(.05, busy, pay)) learned += n.what == Crew::News::LEARNED; CHECK(learned == 1); CHECK(c.Find(id)->skill == skill + 1); CHECK(c.Find(id)->wage > wage);
    // no money: three hours of patience, then they quit. When it comes in time all is paid, once
    money = 0; int unpaid = 0, quit = 0; for (int i = 0; i < 50; i++) for (const auto& n : c.Pass(.05, busy, pay)) (n.what == Crew::News::UNPAID ? unpaid : quit)++; CHECK(unpaid == 2 && quit == 0); money = 1e5; const double before = spent; for (int i = 0; i < 20; i++) c.Pass(.05, busy, pay); CHECK(spent > before); CHECK(c.Owed() < c.Find(id)->wage); CHECK(c.Find(id)->missed == 0);
    money = 0; for (int i = 0; i < 120 && !quit; i++) for (const auto& n : c.Pass(.05, busy, pay)) quit += n.what == Crew::News::QUIT; CHECK(quit == 1); CHECK(c.Hired().empty());
    CHECK(c.Pass(5, busy, pay).empty());
    // other people on another day
    const std::string one = c.Asking()[0].name + c.Asking()[1].name; for (int i = 0; i < 200; i++) c.Pass(.05, idle, pay); CHECK(c.Asking()[0].name + c.Asking()[1].name != one); std::map<int, int> skills; for (int k = 0; k < 200; k++) { for (int i = 0; i < 10; i++) c.Pass(.8, idle, pay); for (const Person& p : c.Asking()) { skills[p.skill]++; CHECK(p.wage >= 20 && p.wage < 45); } } CHECK(skills[1] > skills[3] && skills[3] > 0 && !skills.count(5));
    base::Data none; Crew e; e.Load(none); CHECK(e.Hired().empty());
    return Done();
}
