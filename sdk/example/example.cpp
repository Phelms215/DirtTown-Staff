// An example for the Staff SDK: Alt+Y has 5 m3 of gravel brought to where you stand.
#include "../../third_party/modloader/modloader.h"
#include "staff.h"

static const MLApi* ml;
static const StaffApi* staff;
static void Done(uint32_t, int delivered, double left) { ml->Log("staff_example", delivered ? "all of it is here" : "%.1f m3 did not come", left); }
static void Tick(uintptr_t site) {
    static bool asked = false;
    if (!asked) { asked = true; staff = StaffBind(); }
    double me[3];
    if (!site || !staff || !ml->KeyPressed("staff_example", "gravel, please") || !ml->PlayerPos(site, me)) return;
    const StaffOrder order = { "gravel", "Gravel", STAFF_LOOSE, 5, { me[0], me[2] } };
    char why[128];
    if (!staff->Send("staff_example", &order, &Done, why, sizeof why)) ml->Toast(why);
}
BOOL WINAPI DllMain(HINSTANCE, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH && (ml = MLBind()) != nullptr) ml->Subscribe("staff_example", ML_TICK, (void*)&Tick);
    return TRUE;
}
