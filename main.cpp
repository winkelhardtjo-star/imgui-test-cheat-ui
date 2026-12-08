// NORTHLINE — standalone visual test menu.
// Looks like a modern in-game panel. Nothing here talks to a game.
// Win32 + DirectX 11. Needs current Dear ImGui (1.91+) and the Windows SDK.

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <cstdio>
#include <cstring>

#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxgi.lib")

static ID3D11Device*           g_pd3dDevice = nullptr;
static ID3D11DeviceContext*    g_pd3dDeviceContext = nullptr;
static IDXGISwapChain*         g_pSwapChain = nullptr;
static bool                    g_SwapChainOccluded = false;
static UINT                    g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static ImFont* g_font = nullptr;
static ImFont* g_font_bold = nullptr;

enum Page
{
    Page_Stats = 0,
    Page_Movement,
    Page_Vision,
    Page_World,
    Page_Inventory,
    Page_Settings,
    Page_COUNT
};

enum ThemeId
{
    Theme_Midnight = 0,
    Theme_Winter,
    Theme_Aurora,
    Theme_Ember,
    Theme_COUNT
};

struct Theme
{
    const char* name;
    const char* blurb;
    ImVec4 window;
    ImVec4 sidebar;
    ImVec4 card;
    ImVec4 line;
    ImVec4 text;
    ImVec4 muted;
    ImVec4 accent;
    ImVec4 track;
};

struct State
{
    bool godmode = false;
    bool one_hit = false;
    bool no_fall = true;
    float heal = 100.f;

    bool inf_stamina = true;
    float walk = 4.f;
    float run = 3.f;
    float crouch = 5.f;
    float swim = 1.4f;
    bool inf_jumps = false;
    bool no_tumble = false;
    bool bhop = false;
    bool fly = false;

    bool boxes = true;
    bool names = true;
    bool bars = true;
    bool bones = false;
    bool distance = true;
    bool glow = false;
    bool fullbright = false;
    bool crosshair = true;
    float fov = 90.f;

    bool strength = true;
    bool range = true;
    bool no_overcharge = false;
    float time_of_day = 18.f;
    int weather = 1;
    float fog = 0.35f;
    float gravity = 1.f;

    int page = Page_Stats;
    int theme = Theme_Winter;
    float density = 1.f;
    bool show_fps = true;
    bool open = true;
};

static State g;
static double g_toast_until = 0.0;
static char g_toast[96] = "";

static Theme Themes[Theme_COUNT] = {
    { "Midnight", "Blue on charcoal",
      ImVec4(0.07f, 0.07f, 0.08f, 1.f), ImVec4(0.09f, 0.09f, 0.11f, 1.f),
      ImVec4(0.11f, 0.11f, 0.13f, 1.f), ImVec4(1.f, 1.f, 1.f, 0.06f),
      ImVec4(0.93f, 0.93f, 0.95f, 1.f), ImVec4(0.55f, 0.56f, 0.62f, 1.f),
      ImVec4(0.27f, 0.52f, 1.00f, 1.f), ImVec4(1.f, 1.f, 1.f, 0.08f) },
    { "Winter", "Ice, snow, pale blue",
      ImVec4(0.05f, 0.07f, 0.11f, 1.f), ImVec4(0.07f, 0.10f, 0.15f, 1.f),
      ImVec4(0.09f, 0.13f, 0.19f, 1.f), ImVec4(0.65f, 0.82f, 1.f, 0.12f),
      ImVec4(0.93f, 0.96f, 1.00f, 1.f), ImVec4(0.58f, 0.70f, 0.82f, 1.f),
      ImVec4(0.45f, 0.78f, 0.98f, 1.f), ImVec4(0.55f, 0.75f, 1.f, 0.12f) },
    { "Aurora", "Green night sky",
      ImVec4(0.04f, 0.07f, 0.07f, 1.f), ImVec4(0.06f, 0.10f, 0.09f, 1.f),
      ImVec4(0.08f, 0.13f, 0.12f, 1.f), ImVec4(0.55f, 1.f, 0.75f, 0.10f),
      ImVec4(0.90f, 0.97f, 0.93f, 1.f), ImVec4(0.52f, 0.70f, 0.62f, 1.f),
      ImVec4(0.25f, 0.86f, 0.62f, 1.f), ImVec4(0.30f, 1.f, 0.70f, 0.10f) },
    { "Ember", "Warm dark orange",
      ImVec4(0.09f, 0.06f, 0.05f, 1.f), ImVec4(0.12f, 0.08f, 0.07f, 1.f),
      ImVec4(0.15f, 0.10f, 0.08f, 1.f), ImVec4(1.f, 0.70f, 0.40f, 0.12f),
      ImVec4(1.00f, 0.94f, 0.90f, 1.f), ImVec4(0.75f, 0.60f, 0.50f, 1.f),
      ImVec4(1.00f, 0.55f, 0.28f, 1.f), ImVec4(1.f, 0.55f, 0.30f, 0.12f) },
};

static void Toast(const char* text)
{
    std::snprintf(g_toast, sizeof(g_toast), "%s", text);
    g_toast_until = ImGui::GetTime() + 1.8;
}

static ImU32 Col32(const ImVec4& c, float a_mul = 1.f)
{
    ImVec4 v = c;
    v.w *= a_mul;
    return ImGui::ColorConvertFloat4ToU32(v);
}

static void ApplyTheme()
{
    const Theme& t = Themes[g.theme];
    ImGuiStyle& s = ImGui::GetStyle();
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = t.text;
    c[ImGuiCol_TextDisabled] = t.muted;
    c[ImGuiCol_WindowBg] = t.window;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = t.card;
    c[ImGuiCol_Border] = t.line;
    c[ImGuiCol_FrameBg] = t.track;
    c[ImGuiCol_FrameBgHovered] = ImVec4(t.accent.x, t.accent.y, t.accent.z, 0.22f);
    c[ImGuiCol_FrameBgActive] = ImVec4(t.accent.x, t.accent.y, t.accent.z, 0.32f);
    c[ImGuiCol_TitleBg] = t.sidebar;
    c[ImGuiCol_TitleBgActive] = t.sidebar;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(t.muted.x, t.muted.y, t.muted.z, 0.35f);
    c[ImGuiCol_ScrollbarGrabHovered] = t.accent;
    c[ImGuiCol_ScrollbarGrabActive] = t.accent;
    c[ImGuiCol_CheckMark] = t.accent;
    c[ImGuiCol_SliderGrab] = ImVec4(0.96f, 0.97f, 0.99f, 1.f);
    c[ImGuiCol_SliderGrabActive] = t.accent;
    c[ImGuiCol_Button] = ImVec4(t.accent.x, t.accent.y, t.accent.z, 0.16f);
    c[ImGuiCol_ButtonHovered] = ImVec4(t.accent.x, t.accent.y, t.accent.z, 0.30f);
    c[ImGuiCol_ButtonActive] = t.accent;
    c[ImGuiCol_Header] = ImVec4(t.accent.x, t.accent.y, t.accent.z, 0.18f);
    c[ImGuiCol_HeaderHovered] = ImVec4(t.accent.x, t.accent.y, t.accent.z, 0.28f);
    c[ImGuiCol_HeaderActive] = t.accent;
    c[ImGuiCol_Separator] = t.line;

    static ImVec2 base_pad(0, 0);
    static ImVec2 base_gap(0, 0);
    static bool captured = false;
    if (!captured)
    {
        base_pad = s.FramePadding;
        base_gap = s.ItemSpacing;
        captured = true;
    }
    s.FramePadding = ImVec2(base_pad.x * g.density, base_pad.y * g.density);
    s.ItemSpacing = ImVec2(base_gap.x, base_gap.y * g.density);
}

static void DrawIcon(ImDrawList* dl, int kind, ImVec2 c, ImU32 col)
{
    const float r = 6.5f;
    if (kind == Page_Stats)
    {
        dl->AddRectFilled(ImVec2(c.x - 6, c.y + 1), ImVec2(c.x - 3, c.y + 6), col, 1.f);
        dl->AddRectFilled(ImVec2(c.x - 1.5f, c.y - 4), ImVec2(c.x + 1.5f, c.y + 6), col, 1.f);
        dl->AddRectFilled(ImVec2(c.x + 3, c.y - 1), ImVec2(c.x + 6, c.y + 6), col, 1.f);
    }
    else if (kind == Page_Movement)
    {
        dl->AddTriangleFilled(ImVec2(c.x, c.y - r), ImVec2(c.x - 5.5f, c.y + 4), ImVec2(c.x + 5.5f, c.y + 4), col);
    }
    else if (kind == Page_Vision)
    {
        dl->AddCircle(c, r, col, 20, 1.6f);
        dl->AddCircleFilled(c, 2.2f, col);
    }
    else if (kind == Page_World)
    {
        dl->AddQuadFilled(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y), col);
    }
    else if (kind == Page_Inventory)
    {
        dl->AddRect(ImVec2(c.x - r, c.y - 4), ImVec2(c.x + r, c.y + r), col, 2.f, 0, 1.6f);
        dl->AddLine(ImVec2(c.x - r, c.y - 1), ImVec2(c.x + r, c.y - 1), col, 1.6f);
    }
    else
    {
        dl->AddCircle(c, r, col, 16, 1.6f);
        dl->AddCircleFilled(c, 2.0f, col);
    }
}

static void DrawToggle(ImDrawList* dl, ImVec2 p, bool on)
{
    const Theme& t = Themes[g.theme];
    const float w = 40.f, h = 22.f;
    ImU32 bg = on ? Col32(t.accent) : IM_COL32(255, 255, 255, 28);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bg, h * 0.5f);
    float x = on ? (p.x + w - h + 2.f) : (p.x + 2.f);
    dl->AddCircleFilled(ImVec2(x + (h - 4.f) * 0.5f, p.y + h * 0.5f), (h - 6.f) * 0.5f, IM_COL32(255, 255, 255, 245));
}

static void RowToggle(const char* label, const char* desc, bool* v)
{
    const Theme& t = Themes[g.theme];
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = desc && desc[0] ? 48.f : 34.f;
    ImGui::InvisibleButton("##row", ImVec2(w, h));
    if (ImGui::IsItemClicked())
        *v = !*v;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (ImGui::IsItemHovered())
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 12), 8.f);
    dl->AddText(ImVec2(p.x + 8.f, p.y + (desc && desc[0] ? 6.f : 8.f)), Col32(t.text), label);
    if (desc && desc[0])
        dl->AddText(ImVec2(p.x + 8.f, p.y + 26.f), Col32(t.muted), desc);
    DrawToggle(dl, ImVec2(p.x + w - 50.f, p.y + (h - 22.f) * 0.5f), *v);
    ImGui::PopID();
}

static bool FillSlider(const char* id, float* v, float mn, float mx)
{
    const Theme& t = Themes[g.theme];
    ImGui::PushID(id);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    const float h = 8.f;
    ImGui::InvisibleButton("##sl", ImVec2(w, 22.f));
    if (ImGui::IsItemActive())
    {
        float u = (ImGui::GetIO().MousePos.x - p.x) / w;
        if (u < 0.f) u = 0.f;
        if (u > 1.f) u = 1.f;
        *v = mn + u * (mx - mn);
    }
    float u = (mx == mn) ? 0.f : (*v - mn) / (mx - mn);
    if (u < 0.f) u = 0.f;
    if (u > 1.f) u = 1.f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float y = p.y + 7.f;
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w, y + h), Col32(t.track), h * 0.5f);
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w * u, y + h), Col32(t.accent), h * 0.5f);
    dl->AddCircleFilled(ImVec2(p.x + w * u, y + h * 0.5f), 7.f, IM_COL32(250, 252, 255, 255));
    ImGui::PopID();
    return ImGui::IsItemActive();
}

static void ValueRow(const char* label, float* v, float mn, float mx, const char* fmt)
{
    const Theme& t = Themes[g.theme];
    char buf[32];
    std::snprintf(buf, sizeof(buf), fmt, *v);
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(buf).x;
    ImGui::SetCursorPosX(right);
    ImGui::TextColored(t.accent, "%s", buf);
    FillSlider(label, v, mn, mx);
    ImGui::Dummy(ImVec2(0, 4));
}

static bool Pill(const char* label)
{
    const Theme& t = Themes[g.theme];
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.f, 6.f));
    ImGui::PushStyleColor(ImGuiCol_Text, t.accent);
    bool pressed = ImGui::Button(label);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return pressed;
}

static void Section(const char* title)
{
    const Theme& t = Themes[g.theme];
    ImGui::Dummy(ImVec2(0, 2));
    ImGui::TextColored(t.muted, "%s", title);
    ImGui::Dummy(ImVec2(0, 2));
}

static void BeginCard(const char* id)
{
    const Theme& t = Themes[g.theme];
    ImGui::PushStyleColor(ImGuiCol_ChildBg, t.card);
    ImGui::PushStyleColor(ImGuiCol_Border, t.line);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 12.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.f, 12.f));
    ImGui::BeginChild(id, ImVec2(0, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
}

static void EndCard()
{
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::Dummy(ImVec2(0, 10));
}

static void PageStats()
{
    BeginCard("health");
    Section("HEALTH");
    RowToggle("Godmode", "Damage is ignored in this preview", &g.godmode);
    RowToggle("One hit", nullptr, &g.one_hit);
    RowToggle("No fall damage", nullptr, &g.no_fall);
    ImGui::Dummy(ImVec2(0, 6));
    ValueRow("Heal amount", &g.heal, 1.f, 100.f, "%.0f");
    if (Pill("Heal to max"))
        Toast("Preview only — nothing was healed");
    EndCard();
}

static void PageMovement()
{
    BeginCard("move");
    Section("MOVEMENT");
    RowToggle("Infinite stamina", nullptr, &g.inf_stamina);
    ImGui::Dummy(ImVec2(0, 4));
    ValueRow("Walking speed", &g.walk, 1.f, 8.f, "x%.1f");
    ValueRow("Running speed", &g.run, 1.f, 8.f, "x%.1f");
    ValueRow("Crouching speed", &g.crouch, 1.f, 8.f, "x%.1f");
    ValueRow("Swim speed", &g.swim, 1.f, 6.f, "x%.1f");
    RowToggle("Infinite jumps", nullptr, &g.inf_jumps);
    RowToggle("Don't tumble", "Ignore knockback in this preview", &g.no_tumble);
    RowToggle("Bunny hop", nullptr, &g.bhop);
    RowToggle("Fly", nullptr, &g.fly);
    EndCard();
}

static void PageVision()
{
    BeginCard("vision");
    Section("VISION");
    RowToggle("Boxes", nullptr, &g.boxes);
    RowToggle("Names", nullptr, &g.names);
    RowToggle("Health bars", nullptr, &g.bars);
    RowToggle("Skeletons", nullptr, &g.bones);
    RowToggle("Distance", nullptr, &g.distance);
    RowToggle("Item glow", nullptr, &g.glow);
    RowToggle("Fullbright", nullptr, &g.fullbright);
    RowToggle("Crosshair", nullptr, &g.crosshair);
    ImGui::Dummy(ImVec2(0, 4));
    ValueRow("Field of view", &g.fov, 60.f, 140.f, "%.0f");
    EndCard();
}

static void PageWorld()
{
    const char* weather[] = { "Clear", "Snow", "Blizzard", "Fog", "Aurora" };
    BeginCard("grab");
    Section("INTERACT");
    RowToggle("High strength", "Preview flag only", &g.strength);
    RowToggle("Unlimited range", nullptr, &g.range);
    RowToggle("No overcharge", nullptr, &g.no_overcharge);
    EndCard();

    BeginCard("world");
    Section("WORLD");
    ValueRow("Time of day", &g.time_of_day, 0.f, 24.f, "%.0fh");
    ImGui::TextUnformatted("Weather");
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("##weather", &g.weather, weather, IM_ARRAYSIZE(weather));
    ImGui::Dummy(ImVec2(0, 6));
    ValueRow("Fog", &g.fog, 0.f, 1.f, "%.2f");
    ValueRow("Gravity", &g.gravity, 0.2f, 2.f, "%.2f");
    EndCard();
}

static void PageInventory()
{
    BeginCard("kits");
    Section("KITS");
    ImGui::TextDisabled("Buttons only update this window.");
    ImGui::Dummy(ImVec2(0, 4));
    const char* kits[] = { "Med kit", "Flare", "Lockpick", "Ration", "Beacon", "Cloak" };
    for (int i = 0; i < 6; ++i)
    {
        if (Pill(kits[i]))
        {
            char b[64];
            std::snprintf(b, sizeof(b), "%s is a preview button", kits[i]);
            Toast(b);
        }
        if ((i % 3) != 2)
            ImGui::SameLine();
    }
    EndCard();

    BeginCard("packs");
    Section("PACKS");
    if (Pill("Large")) Toast("Preview only");
    ImGui::SameLine();
    if (Pill("Medium")) Toast("Preview only");
    ImGui::SameLine();
    if (Pill("Small")) Toast("Preview only");
    EndCard();
}

static void PageSettings(bool* done)
{
    BeginCard("themes");
    Section("THEME");
    for (int i = 0; i < Theme_COUNT; ++i)
    {
        const Theme& t = Themes[i];
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        ImGui::InvisibleButton("##theme", ImVec2(w, 52.f));
        if (ImGui::IsItemClicked())
            g.theme = i;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 bg = Col32(t.card);
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + 48.f), bg, 10.f);
        dl->AddRectFilled(ImVec2(p.x + 10, p.y + 12), ImVec2(p.x + 28, p.y + 36), Col32(t.accent), 4.f);
        dl->AddText(ImVec2(p.x + 38, p.y + 8), Col32(Themes[g.theme].text), t.name);
        dl->AddText(ImVec2(p.x + 38, p.y + 26), Col32(Themes[g.theme].muted), t.blurb);
        if (g.theme == i)
            dl->AddRect(p, ImVec2(p.x + w, p.y + 48.f), Col32(t.accent), 10.f, 0, 1.6f);
        ImGui::PopID();
    }
    EndCard();

    BeginCard("ui");
    Section("WINDOW");
    ValueRow("Density", &g.density, 0.85f, 1.25f, "%.2f");
    RowToggle("Show framerate", nullptr, &g.show_fps);
    ImGui::Dummy(ImVec2(0, 6));
    if (Pill("Reset preview values"))
    {
        int theme = g.theme;
        g = State();
        g.theme = theme;
        g.page = Page_Settings;
        Toast("Preview values reset");
    }
    ImGui::SameLine();
    if (Pill("Close"))
        *done = true;
    EndCard();
}

static void DrawSidebar()
{
    const Theme& t = Themes[g.theme];
    static const char* names[] = { "Stats", "Movement", "Vision", "World", "Inventory", "Settings" };

    ImGui::PushStyleColor(ImGuiCol_ChildBg, t.sidebar);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.f, 16.f));
    ImGui::BeginChild("##side", ImVec2(210.f, 0.f), ImGuiChildFlags_AlwaysUseWindowPadding);

    if (g_font_bold)
        ImGui::PushFont(g_font_bold);
    ImGui::TextUnformatted("NORTHLINE");
    if (g_font_bold)
        ImGui::PopFont();
    ImGui::TextColored(t.muted, "visual test");
    ImGui::Dummy(ImVec2(0, 10));
    ImGui::PushStyleColor(ImGuiCol_Separator, t.line);
    ImGui::Separator();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, 8));

    for (int i = 0; i < Page_COUNT; ++i)
    {
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        const float h = 36.f;
        ImGui::InvisibleButton("##nav", ImVec2(w, h));
        if (ImGui::IsItemClicked())
            g.page = i;
        bool on = g.page == i;
        bool hov = ImGui::IsItemHovered();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (on)
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Col32(t.accent, 0.18f), 8.f);
        else if (hov)
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 12), 8.f);
        ImU32 ic = on ? Col32(t.accent) : Col32(t.muted);
        DrawIcon(dl, i, ImVec2(p.x + 18.f, p.y + h * 0.5f), ic);
        dl->AddText(ImVec2(p.x + 36.f, p.y + 9.f), on ? Col32(t.text) : Col32(t.muted), names[i]);
        ImGui::PopID();
        ImGui::Dummy(ImVec2(0, 4));
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

static void DrawContent(bool* done)
{
    const Theme& t = Themes[g.theme];
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.f, 16.f));
    ImGui::BeginChild("##content", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);

    const char* titles[] = { "Stats", "Movement", "Vision", "World", "Inventory", "Settings" };
    if (g_font_bold)
        ImGui::PushFont(g_font_bold);
    ImGui::TextUnformatted(titles[g.page]);
    if (g_font_bold)
        ImGui::PopFont();
    ImGui::TextColored(t.muted, "Local preview. These switches do not leave this window.");
    ImGui::Dummy(ImVec2(0, 8));

    float gap = 12.f;
    float col_w = (ImGui::GetContentRegionAvail().x - gap) * 0.5f;
    if (col_w < 220.f)
        col_w = 0.f;

    if (col_w > 0.f)
    {
        ImGui::BeginChild("##c0", ImVec2(col_w, 0), ImGuiChildFlags_None);
        if (g.page == Page_Stats) PageStats();
        else if (g.page == Page_Movement) PageMovement();
        else if (g.page == Page_Vision) PageVision();
        else if (g.page == Page_World) PageWorld();
        else if (g.page == Page_Inventory) PageInventory();
        else PageSettings(done);
        ImGui::EndChild();

        ImGui::SameLine(0.f, gap);
        ImGui::BeginChild("##c1", ImVec2(0, 0), ImGuiChildFlags_None);
        if (g.page == Page_Stats) PageMovement();
        else if (g.page == Page_Movement) PageVision();
        else if (g.page == Page_Vision) PageWorld();
        else if (g.page == Page_World) PageInventory();
        else if (g.page == Page_Inventory) PageStats();
        else
        {
            BeginCard("about");
            Section("ABOUT");
            ImGui::TextWrapped("NORTHLINE is a standalone test menu. Pick a theme, flip switches, drag sliders. Nothing is injected and no other program is modified.");
            ImGui::Dummy(ImVec2(0, 6));
            ImGui::TextDisabled("Insert shows and hides this window.");
            EndCard();
        }
        ImGui::EndChild();
    }
    else
    {
        if (g.page == Page_Stats) PageStats();
        else if (g.page == Page_Movement) PageMovement();
        else if (g.page == Page_Vision) PageVision();
        else if (g.page == Page_World) PageWorld();
        else if (g.page == Page_Inventory) PageInventory();
        else PageSettings(done);
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
}

static void DrawToast()
{
    if (ImGui::GetTime() > g_toast_until || g_toast[0] == 0)
        return;
    const Theme& t = Themes[g.theme];
    ImVec2 ts = ImGui::CalcTextSize(g_toast);
    ImVec2 pad(14.f, 8.f);
    ImVec2 wp = ImGui::GetWindowPos();
    ImVec2 ws = ImGui::GetWindowSize();
    ImVec2 p(wp.x + (ws.x - ts.x) * 0.5f - pad.x, wp.y + ws.y - 46.f);
    ImVec2 q(p.x + ts.x + pad.x * 2.f, p.y + ts.y + pad.y * 2.f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p, q, Col32(t.card), 10.f);
    dl->AddRect(p, q, Col32(t.accent, 0.8f), 10.f, 0, 1.2f);
    dl->AddText(ImVec2(p.x + pad.x, p.y + pad.y), Col32(t.text), g_toast);
}

int main(int, char**)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"NORTHLINE", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"NORTHLINE", WS_OVERLAPPEDWINDOW, 80, 80, (int)(1180 * main_scale), (int)(760 * main_scale), nullptr, nullptr, wc.hInstance, nullptr);

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 16.f;
    style.ChildRounding = 12.f;
    style.FrameRounding = 8.f;
    style.GrabRounding = 8.f;
    style.PopupRounding = 10.f;
    style.ScrollbarRounding = 8.f;
    style.WindowBorderSize = 0.f;
    style.ChildBorderSize = 1.f;
    style.FrameBorderSize = 0.f;
    style.WindowPadding = ImVec2(10.f, 10.f);
    style.ItemSpacing = ImVec2(8.f, 6.f);
    style.GrabMinSize = 16.f;
    style.ScaleAllSizes(main_scale);
    style.FontScaleDpi = main_scale;

    g_font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 17.f);
    g_font_bold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 20.f);
    if (!g_font)
        g_font = io.Fonts->AddFontDefault();
    if (!g_font_bold)
        g_font_bold = g_font;

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        if (GetAsyncKeyState(VK_INSERT) & 1)
            g.open = !g.open;

        if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        ApplyTheme();

        if (g_font)
            ImGui::PushFont(g_font);

        if (g.open)
        {
            const Theme& t = Themes[g.theme];
            ImGui::SetNextWindowSize(ImVec2(980.f * main_scale, 640.f * main_scale), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowPos(ImVec2(80, 60), ImGuiCond_FirstUseEver);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.f, 8.f));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, t.window);
            ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse;
            ImGui::Begin("##northline", &g.open, flags);

            DrawSidebar();
            ImGui::SameLine(0.f, 8.f);
            DrawContent(&done);
            DrawToast();

            if (g.show_fps)
            {
                char fps[64];
                std::snprintf(fps, sizeof(fps), "%.0f fps", io.Framerate);
                ImVec2 ts = ImGui::CalcTextSize(fps);
                ImVec2 wp = ImGui::GetWindowPos();
                ImVec2 ws = ImGui::GetWindowSize();
                ImGui::GetWindowDrawList()->AddText(ImVec2(wp.x + ws.x - ts.x - 18.f, wp.y + 16.f), Col32(t.muted), fps);
            }

            ImGui::End();
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
        }
        else
        {
            ImGui::SetNextWindowPos(ImVec2(16, 16), ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(0.85f);
            ImGui::Begin("##hint", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
            ImGui::TextUnformatted("Insert — show NORTHLINE");
            ImGui::End();
        }

        if (g_font)
            ImGui::PopFont();

        ImGui::Render();
        const Theme& t = Themes[g.theme];
        const float clear_color[4] = { t.window.x * 0.45f, t.window.y * 0.45f, t.window.z * 0.55f, 1.f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        HRESULT hr = g_pSwapChain->Present(1, 0);
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
