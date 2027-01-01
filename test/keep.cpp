// What is kept with a save and with the company, when a mod is missing today or a newer version of ours wrote it
#include "../src/work/crew.h"
#include "../src/work/rows.h"
#include "check.h"
using namespace base;
static bool Has(const std::string& t, const char* w) { return t.find(w) != std::string::npos && t.find(w) == t.rfind(w); }
int main() {
    const std::string was = "[[flag]]\nwhat = \"gate\"\nat = [1, 2]\n\n[[truck]]\nitem = \"gone_truck\"\nat = [3, 4]\n\n[[truck]]\nitem = \"dump_truck\"\nat = [5, 6]\n\n[[driver]]\nperson = 1\nitem = \"gone_truck\"\nat = [7, 8]\npace = .6\nloading = [1, 1]\ntipping = [2, 2]\n\n"
        "[[job]]\nkind = \"trench\"\nperson = 2\nitem = \"gone_digger\"\nat = [9, 9]\npace = .6\nx = [1, 2]\ny = [1, 2]\nz = [1, 2]\n\n[[job]]\nkind = \"errand\"\nperson = 3\nitem = \"\"\nat = [0, 0]\nwhat = \"go\"\n\n[[job]]\nkind = \"weld\"\nperson = 4\nitem = \"dump_truck\"\nat = [0, 0]\n\n[[flag]]\nwhat = \"lunch\"\nat = [3, 3]\n\n[[canteen]]\nsoup = 1\n";
    const auto gone = [](const std::string&, uint32_t, const Table* t) { return t && t->Text("item").rfind("gone_", 0) == 0; };
    Data d; std::string why; CHECK(Parse(was, &d, &why)); const std::string all = Write(d); Rest r; r.Open(&d, work::ROWS, gone);
    CHECK(d.All("flag").size() == 1 && d.All("truck").size() == 1 && d.All("driver").empty() && d.All("job").size() == 1);      // what the mod sees
    CHECK(r.Waits().size() == 3); Data o = d; r.Add(&o); const std::string once = Write(o);
    for (const char* w : { "gone_digger", "\"weld\"", "\"lunch\"", "soup = 1", "pace = 0.6\nloading", "[3, 4]" }) CHECK(Has(once, w));
    for (int i = 0; i < 100; i++) { Data n; CHECK(Parse(Write(o), &n, &why)); Rest q; q.Open(&n, work::ROWS, gone); o = n; q.Add(&o); } CHECK(Write(o) == once);      // sessions without the pack: it does not grow
    { Data n = o; Rest q; q.Open(&n, work::ROWS, nullptr); CHECK(n.All("driver").size() == 1 && n.All("truck").size() == 2 && n.All("job").size() == 2 && q.Waits().empty()); }      // the pack is back
    { Data n = o; Rest q; q.Open(&n, work::ROWS, gone); n.Add("job").Set("kind", "errand").Set("person", 2); q.Add(&n); CHECK(!Has(Write(n), "gone_digger")); }      // the one who waited was given other work meanwhile

    work::Crew c; Data f; CHECK(Parse("format = 2\nmark = \"m\"\nunion = true\nnext = 9\n\n[[person]]\nid = 3\nname = \"Ann\"\nskill = 2\nwage = 30\nshoes = 44\n\n[[person]]\nid = 5\n\n[[office]]\nat = [1, 2]\n", &f, &why)); c.Load(f);
    CHECK(c.Hired().size() == 1); const std::string kept = Write(c.Save()); for (const char* w : { "format = 2", "union = true", "shoes = 44", "id = 5", "[[office]]" }) CHECK(Has(kept, w));
    for (int i = 0; i < 50; i++) c.Load(c.Save());
    CHECK(Write(c.Save()) == kept && c.Fire(3) && Write(c.Save()).find("shoes") == std::string::npos);      // who was let go is gone for good
    return Done();
}
