#include "names.h"
#include "core.h"
#include "game/people.h"
#include "guests.h"
#include "imgui.h"
#include <algorithm>
#include <cstdlib>

using namespace core;
namespace names {
static int shown = -1;                                             // -1: not asked yet
bool Shown() { if (shown < 0) shown = Yes("names over workers"); return shown != 0; }
void Show(bool on) { shown = on; ml->SetSetting(MOD, "names over workers", on ? "yes" : "no"); }
void Frame(uintptr_t site) {
    people::Eye eye; MLImGui g;
    if (!Shown() || (eco && eco->IsOpen())) return;
    const auto all = guests::Names(site);
    if (all.empty() || !people::EyeOf(site, &eye) || !ml->ImGui(&g) || !g.context) return;
    ImGui::SetAllocatorFunctions(g.alloc, g.free, g.user); ImGui::SetCurrentContext((ImGuiContext*)g.context);
    const ImGuiViewport* v = ImGui::GetMainViewport(); ImDrawList* d = ImGui::GetBackgroundDrawList(); ImFont* font = g.font_bold ? (ImFont*)g.font_bold : ImGui::GetFont();
    const double within = std::clamp(atof(Setting("names within").c_str()), 2., 60.);
    for (const auto& n : all) {
        const work::Seen s = work::SeenFrom(eye.at, eye.yaw, eye.pitch, eye.fov, v->Size.x, v->Size.y, n.at);
        const float a = (float)work::NameShows(s.away, within), size = (s.away < 5 ? 20.f : 17.f) * (g.scale > 0 ? g.scale : 1);
        if (!s.there || a <= 0) continue;
        const ImVec2 t = font->CalcTextSizeA(size, 1e9f, 0, n.name.c_str()); const float px = size * .45f, py = size * .2f;
        const ImVec2 p(v->Pos.x + (float)s.x - t.x / 2, v->Pos.y + (float)s.y - t.y - py);
        d->AddRectFilled(ImVec2(p.x - px, p.y - py), ImVec2(p.x + t.x + px, p.y + t.y + py), IM_COL32(20, 22, 26, (int)(150 * a)), size * .3f);
        d->AddText(font, size, p, IM_COL32(255, 255, 255, (int)(245 * a)), n.name.c_str());
    }
}
}
