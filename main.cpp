// NORTHLINE
// One window. Display-only CS-style feature list. Nothing here talks to a game.

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <tchar.h>
#include <cstdio>
#include <cstring>
#include <cmath>

#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

static ID3D11Device*           g_pd3dDevice = nullptr;
static ID3D11DeviceContext*    g_pd3dDeviceContext = nullptr;
static IDXGISwapChain*         g_pSwapChain = nullptr;
static bool                    g_SwapChainOccluded = false;
static UINT                    g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
static HWND                    g_hwnd = nullptr;
static float                   g_dpi = 1.f;

static float Damp(float cur, float target, float speed)
{
    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.f) dt = 1.f / 60.f;
    if (dt > 0.05f) dt = 0.05f;
    float k = 1.f - expf(-speed * dt);
    return cur + (target - cur) * k;
}

struct AnimSlot { ImGuiID id; float v; bool used; };
static AnimSlot g_anim[192];

static float* Anim(ImGuiID id, float init)
{
    int free_i = -1;
    for (int i = 0; i < 192; ++i)
    {
        if (g_anim[i].used && g_anim[i].id == id)
            return &g_anim[i].v;
        if (!g_anim[i].used && free_i < 0)
            free_i = i;
    }
    if (free_i < 0) free_i = 0;
    g_anim[free_i].id = id;
    g_anim[free_i].v = init;
    g_anim[free_i].used = true;
    return &g_anim[free_i].v;
}

static ImU32 LerpU32(ImU32 a, ImU32 b, float t)
{
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    int ar = (a >> 0) & 255, ag = (a >> 8) & 255, ab = (a >> 16) & 255, aa = (a >> 24) & 255;
    int br = (b >> 0) & 255, bg = (b >> 8) & 255, bb = (b >> 16) & 255, ba = (b >> 24) & 255;
    int r = (int)(ar + (br - ar) * t);
    int g = (int)(ag + (bg - ag) * t);
    int bl = (int)(ab + (bb - ab) * t);
    int al = (int)(aa + (ba - aa) * t);
    return IM_COL32(r, g, bl, al);
}

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static ImFont* g_font = nullptr;
static ImFont* g_bold = nullptr;

enum Tab
{
    Tab_Legit = 0,
    Tab_Rage,
    Tab_Visuals,
    Tab_Misc,
    Tab_Skins,
    Tab_Config,
    Tab_COUNT
};

struct UI
{
    int tab = Tab_Legit;

    bool legit = false;
    float legit_fov = 4.f;
    float legit_smooth = 6.f;
    int legit_bone = 0;
    bool rcs = false;
    float rcs_x = 80.f;
    float rcs_y = 80.f;
    bool trigger = false;
    float trigger_delay = 40.f;

    bool rage = false;
    bool autofire = false;
    bool silent = false;
    bool autostop = false;
    bool body_aim = false;
    float hitchance = 72.f;
    float mindmg = 25.f;

    bool box = true;
    bool corner = false;
    bool name = true;
    bool health = true;
    bool armor = true;
    bool weapon = true;
    bool ammo = false;
    bool skeleton = false;
    bool snap = false;
    bool glow = false;
    bool chams = false;
    bool radar = false;
    bool bomb = true;
    bool dropped = false;
    bool grenades = false;
    bool night = false;
    float view_fov = 90.f;

    bool bhop = false;
    bool strafe = false;
    bool faststop = false;
    bool noflash = false;
    bool nosmoke = false;
    bool third = false;
    float third_dist = 120.f;
    float viewmodel = 68.f;
    bool hitmarker = false;
    int hitsound = 0;
    char clantag[32] = "NORTHLINE";

    int knife = 0;
    int glove = 0;
    int agent = 0;
    float wear = 0.01f;
    int seed = 1;

    int config = 0;
};

static UI g;

static const ImVec4 kBg(0.00f, 0.00f, 0.00f, 1.f);
static const ImVec4 kSide(0.09f, 0.09f, 0.09f, 1.f);
static const ImVec4 kCard(0.09f, 0.09f, 0.09f, 1.f);
static const ImVec4 kText(1.00f, 1.00f, 1.00f, 1.f);
static const ImVec4 kMuted(0.62f, 0.62f, 0.62f, 1.f);
static const ImVec4 kGreen(1.00f, 1.00f, 1.00f, 1.f);
static const ImVec4 kLine(1.f, 1.f, 1.f, 0.10f);

static void ApplyStyle()
{
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(0, 0);
    s.FramePadding = ImVec2(8, 4);
    s.ItemSpacing = ImVec2(8, 5);
    s.WindowRounding = 0.f;
    s.ChildRounding = 6.f;
    s.FrameRounding = 3.f;
    s.GrabRounding = 3.f;
    s.PopupRounding = 6.f;
    s.WindowBorderSize = 0.f;
    s.ChildBorderSize = 0.f;
    s.FrameBorderSize = 0.f;
    s.ScrollbarSize = 8.f;
    s.GrabMinSize = 10.f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kMuted;
    c[ImGuiCol_WindowBg] = kBg;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = kCard;
    c[ImGuiCol_Border] = kLine;
    c[ImGuiCol_FrameBg] = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(kGreen.x, kGreen.y, kGreen.z, 0.18f);
    c[ImGuiCol_FrameBgActive] = ImVec4(kGreen.x, kGreen.y, kGreen.z, 0.28f);
    c[ImGuiCol_CheckMark] = kGreen;
    c[ImGuiCol_SliderGrab] = ImVec4(1.f, 1.f, 1.f, 1.f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(1.f, 1.f, 1.f, 1.f);
    c[ImGuiCol_Button] = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_ButtonHovered] = ImVec4(kGreen.x, kGreen.y, kGreen.z, 0.20f);
    c[ImGuiCol_ButtonActive] = kGreen;
    c[ImGuiCol_Header] = ImVec4(kGreen.x, kGreen.y, kGreen.z, 0.16f);
    c[ImGuiCol_HeaderHovered] = ImVec4(kGreen.x, kGreen.y, kGreen.z, 0.24f);
    c[ImGuiCol_HeaderActive] = kGreen;
    c[ImGuiCol_Separator] = kLine;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.16f);
}

static bool g_sizing = false;
static float g_cur_w = 0.f, g_cur_h = 0.f, g_tgt_w = 0.f, g_tgt_h = 0.f;
static int g_anchor_x = 0, g_anchor_y = 0;

static void ResizeWindow(int w, int h)
{
    w = (int)(w * g_dpi);
    h = (int)(h * g_dpi);
    int max_w = ::GetSystemMetrics(SM_CXSCREEN) - 40;
    int max_h = ::GetSystemMetrics(SM_CYSCREEN) - 40;
    if (w > max_w) w = max_w;
    if (h > max_h) h = max_h;

    RECT wr;
    ::GetWindowRect(g_hwnd, &wr);
    g_anchor_x = (wr.left + wr.right) / 2;
    g_anchor_y = (wr.top + wr.bottom) / 2;
    g_cur_w = (float)(wr.right - wr.left);
    g_cur_h = (float)(wr.bottom - wr.top);
    g_tgt_w = (float)w;
    g_tgt_h = (float)h;
    g_sizing = true;
}

static void TickWindow()
{
    if (!g_sizing)
        return;
    g_cur_w = Damp(g_cur_w, g_tgt_w, 14.f);
    g_cur_h = Damp(g_cur_h, g_tgt_h, 14.f);
    int w = (int)(g_cur_w + 0.5f);
    int h = (int)(g_cur_h + 0.5f);
    if (fabsf(g_cur_w - g_tgt_w) < 0.8f && fabsf(g_cur_h - g_tgt_h) < 0.8f)
    {
        w = (int)(g_tgt_w + 0.5f);
        h = (int)(g_tgt_h + 0.5f);
        g_sizing = false;
    }
    ::SetWindowPos(g_hwnd, nullptr, g_anchor_x - w / 2, g_anchor_y - h / 2, w, h, SWP_NOZORDER);
}

static bool g_full = false;
static RECT g_before_full = {};

static void MinimizeToTaskbar()
{
    g_sizing = false;
    ::ShowWindow(g_hwnd, SW_MINIMIZE);
}

static void ToggleFullscreen()
{
    g_sizing = false;
    if (!g_full)
    {
        ::GetWindowRect(g_hwnd, &g_before_full);
        HMONITOR mon = ::MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        if (!::GetMonitorInfoW(mon, &mi))
            return;
        RECT r = mi.rcMonitor;
        ::SetWindowPos(g_hwnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_SHOWWINDOW);
        g_full = true;
    }
    else
    {
        int w = g_before_full.right - g_before_full.left;
        int h = g_before_full.bottom - g_before_full.top;
        if (w < 200) w = (int)(720 * g_dpi);
        if (h < 200) h = (int)(460 * g_dpi);
        ::SetWindowPos(g_hwnd, nullptr, g_before_full.left, g_before_full.top, w, h, SWP_NOZORDER);
        g_full = false;
    }
}

static void TitleBar()
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    ImVec2 ws = ImGui::GetWindowSize();
    const float bar = 42.f;
    dl->AddRectFilled(wp, ImVec2(wp.x + ws.x, wp.y + bar), IM_COL32(0, 0, 0, 255));
    dl->AddLine(ImVec2(wp.x, wp.y + bar), ImVec2(wp.x + ws.x, wp.y + bar), IM_COL32(255, 255, 255, 28));

    if (g_bold) ImGui::PushFont(g_bold);
    ImGui::SetCursorPos(ImVec2(16, 11));
    ImGui::TextUnformatted("NORTHLINE");
    if (g_bold) ImGui::PopFont();
    ImGui::SameLine();
    ImGui::SetCursorPosY(14);
    ImGui::TextColored(kMuted, "display only");

    // Right side: red close, yellow small, green big.
    const float r = 7.f;
    const float cy = wp.y + bar * 0.5f;
    const float x0 = wp.x + ws.x - 28.f;
    ImVec2 centers[3] = {
        ImVec2(x0 - 48.f, cy),
        ImVec2(x0 - 24.f, cy),
        ImVec2(x0, cy)
    };
    const ImU32 cols[3] = {
        IM_COL32(255, 95, 87, 255),
        IM_COL32(254, 188, 46, 255),
        IM_COL32(40, 200, 64, 255)
    };
    const char* tips[3] = { "Close", "Taskbar", "Full screen" };

    for (int i = 0; i < 3; ++i)
    {
        ImGui::SetCursorScreenPos(ImVec2(centers[i].x - 12.f, centers[i].y - 12.f));
        ImGui::PushID(i);
        ImGui::InvisibleButton("##win", ImVec2(24, 24));
        float* hv = Anim(ImGui::GetItemID(), 0.f);
        *hv = Damp(*hv, ImGui::IsItemHovered() ? 1.f : 0.f, 18.f);
        float radius = r + *hv * 2.2f;
        ImU32 col = cols[i];
        if (*hv > 0.01f)
        {
            dl->AddCircleFilled(centers[i], radius + 3.f, (col & 0x00FFFFFF) | ((ImU32)(40 + *hv * 50) << 24));
        }
        dl->AddCircleFilled(centers[i], radius, col);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", tips[i]);
        if (ImGui::IsItemClicked())
        {
            if (i == 0) ::PostQuitMessage(0);
            else if (i == 1) MinimizeToTaskbar();
            else ToggleFullscreen();
        }
        ImGui::PopID();
    }

    ImGui::SetCursorScreenPos(ImVec2(wp.x, wp.y));
    ImGui::InvisibleButton("##drag", ImVec2(ws.x - 90.f, bar));
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
    {
        ReleaseCapture();
        ::SendMessage(g_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }
    ImGui::SetCursorPos(ImVec2(0, bar));
}

static bool TabButton(const char* label, bool on, ImVec2* out_min)
{
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    const float h = 34.f;
    ImGui::PushID(label);
    bool hit = ImGui::InvisibleButton("##t", ImVec2(w, h));
    float* hv = Anim(ImGui::GetItemID(), on ? 1.f : 0.f);
    *hv = Damp(*hv, (on || ImGui::IsItemHovered()) ? 1.f : 0.f, 16.f);
    if (out_min) *out_min = p;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (*hv > 0.01f && !on)
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, (int)(14 * *hv)));
    ImU32 text = LerpU32(IM_COL32(150, 150, 150, 255), IM_COL32(255, 255, 255, 255), on ? 1.f : *hv * 0.55f);
    dl->AddText(ImVec2(p.x + 16.f, p.y + 8.f), text, label);
    ImGui::PopID();
    return hit;
}

static void Section(const char* title)
{
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextColored(kGreen, "%s", title);
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 2));
}

static void Check(const char* label, bool* v)
{
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    const float h = 28.f;
    if (ImGui::InvisibleButton("##sw", ImVec2(w, h)))
        *v = !*v;
    float* t = Anim(ImGui::GetItemID(), *v ? 1.f : 0.f);
    *t = Damp(*t, *v ? 1.f : 0.f, 18.f);
    float* hv = Anim(ImGui::GetItemID() + 1, 0.f);
    *hv = Damp(*hv, ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (*hv > 0.01f)
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, (int)(12 * *hv)), 4.f);
    dl->AddText(ImVec2(p.x + 2.f, p.y + 5.f), IM_COL32(230, 230, 232, 255), label);

    const float tw = 36.f, th = 20.f;
    ImVec2 tp(p.x + w - tw - 2.f, p.y + (h - th) * 0.5f);
    ImU32 off = IM_COL32(42, 42, 42, 255);
    ImU32 on = IM_COL32(255, 255, 255, 255);
    dl->AddRectFilled(tp, ImVec2(tp.x + tw, tp.y + th), LerpU32(off, on, *t), th * 0.5f);
    float kx = tp.x + 3.f + *t * (tw - th);
    dl->AddCircleFilled(ImVec2(kx + 7.f, tp.y + th * 0.5f), 7.f, LerpU32(IM_COL32(190, 190, 190, 255), IM_COL32(0, 0, 0, 255), *t));
    ImGui::PopID();
}

static void Slider(const char* label, float* v, float mn, float mx, const char* fmt)
{
    ImGui::SetNextItemWidth(-1.f);
    ImGui::SliderFloat(label, v, mn, mx, fmt);
}

static void Checks2(const char* const* labels, bool** values, int n)
{
    ImGui::Columns(2, "grid", false);
    for (int i = 0; i < n; ++i)
    {
        Check(labels[i], values[i]);
        ImGui::NextColumn();
    }
    ImGui::Columns(1);
}

static void PageLegit()
{
    const char* bones[] = { "Head", "Neck", "Chest", "Stomach" };
    Section("AIMBOT");
    Check("Enabled", &g.legit);
    Slider("Field of view", &g.legit_fov, 1.f, 30.f, "%.1f");
    Slider("Smooth", &g.legit_smooth, 1.f, 20.f, "%.1f");
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("Hitbox", &g.legit_bone, bones, IM_ARRAYSIZE(bones));
    Section("RECOIL");
    Check("Control", &g.rcs);
    Slider("Horizontal", &g.rcs_x, 0.f, 100.f, "%.0f");
    Slider("Vertical", &g.rcs_y, 0.f, 100.f, "%.0f");
    Section("TRIGGER");
    Check("Trigger", &g.trigger);
    Slider("Delay", &g.trigger_delay, 0.f, 250.f, "%.0f ms");
}

static void PageRage()
{
    Section("RAGE");
    Check("Enabled", &g.rage);
    Check("Auto fire", &g.autofire);
    Check("Silent", &g.silent);
    Check("Auto stop", &g.autostop);
    Check("Body aim", &g.body_aim);
    Slider("Hitchance", &g.hitchance, 0.f, 100.f, "%.0f");
    Slider("Minimum damage", &g.mindmg, 1.f, 100.f, "%.0f");
    ImGui::TextColored(kMuted, "Labels only. These do not run.");
}

static void PageVisuals()
{
    Section("PLAYERS");
    const char* labels[] = {
        "Box", "Corner box", "Name", "Health", "Armor", "Weapon",
        "Ammo", "Skeleton", "Snaplines", "Glow", "Chams", "Radar"
    };
    bool* vals[] = {
        &g.box, &g.corner, &g.name, &g.health, &g.armor, &g.weapon,
        &g.ammo, &g.skeleton, &g.snap, &g.glow, &g.chams, &g.radar
    };
    Checks2(labels, vals, 12);
    Section("WORLD");
    Check("Bomb", &g.bomb);
    Check("Dropped weapons", &g.dropped);
    Check("Grenades", &g.grenades);
    Check("Night mode", &g.night);
    Slider("View field of view", &g.view_fov, 60.f, 140.f, "%.0f");
}

static void PageMisc()
{
    const char* sounds[] = { "None", "Bell", "Click", "Blip" };
    Section("MOVEMENT");
    Check("Bunny hop", &g.bhop);
    Check("Auto strafe", &g.strafe);
    Check("Fast stop", &g.faststop);
    Section("REMOVES");
    Check("No flash", &g.noflash);
    Check("No smoke", &g.nosmoke);
    Section("CAMERA");
    Check("Third person", &g.third);
    Slider("Distance", &g.third_dist, 40.f, 300.f, "%.0f");
    Slider("Viewmodel", &g.viewmodel, 54.f, 90.f, "%.0f");
    Section("FEEDBACK");
    Check("Hit marker", &g.hitmarker);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("Hit sound", &g.hitsound, sounds, IM_ARRAYSIZE(sounds));
    ImGui::SetNextItemWidth(-1.f);
    ImGui::InputText("Clan tag", g.clantag, sizeof(g.clantag));
}

static void PageSkins()
{
    const char* knives[] = { "Default", "Bayonet", "Classic", "Flip", "Gut", "Karambit", "M9", "Huntsman", "Falchion", "Butterfly" };
    const char* gloves[] = { "Default", "Sport", "Driver", "Hand wrap", "Moto", "Specialist", "Hydra" };
    const char* agents[] = { "Default", "SAS", "FBI", "ST6", "GIGN", "Spetsnaz" };
    Section("ITEMS");
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("Knife", &g.knife, knives, IM_ARRAYSIZE(knives));
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("Gloves", &g.glove, gloves, IM_ARRAYSIZE(gloves));
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("Agent", &g.agent, agents, IM_ARRAYSIZE(agents));
    Slider("Wear", &g.wear, 0.f, 1.f, "%.3f");
    ImGui::SetNextItemWidth(-1.f);
    ImGui::SliderInt("Seed", &g.seed, 0, 1000);
    ImGui::TextColored(kMuted, "Pickers only. Nothing is applied.");
}

static void PageConfig()
{
    const char* names[] = { "Default", "Legit", "Visuals", "Misc" };
    Section("PROFILES");
    for (int i = 0; i < 4; ++i)
    {
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        bool hit = ImGui::InvisibleButton("##cfg", ImVec2(w, 30.f));
        if (hit)
            g.config = i;
        float* t = Anim(ImGui::GetItemID(), g.config == i ? 1.f : 0.f);
        *t = Damp(*t, g.config == i ? 1.f : 0.f, 14.f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (*t > 0.01f)
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + 30.f), IM_COL32(255, 255, 255, (int)(28 * *t)), 5.f);
        dl->AddText(ImVec2(p.x + 10.f, p.y + 6.f), LerpU32(IM_COL32(170, 170, 170, 255), IM_COL32(255, 255, 255, 255), *t), names[i]);
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, 6));
    if (ImGui::Button("Load", ImVec2(88, 0)))
        ImGui::OpenPopup("note");
    ImGui::SameLine();
    if (ImGui::Button("Save", ImVec2(88, 0)))
        ImGui::OpenPopup("note");
    if (ImGui::BeginPopup("note"))
    {
        ImGui::TextUnformatted("UI only. No file is written.");
        ImGui::EndPopup();
    }
}

static void DrawSidebar(float height)
{
    static const char* names[] = { "Legit", "Rage", "Visuals", "Misc", "Skins", "Config" };
    static float ind_y = -1.f;
    ImVec2 mins[Tab_COUNT];

    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kCard);
    ImGui::BeginChild("##side", ImVec2(150.f, height), ImGuiChildFlags_None);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    ImGui::Dummy(ImVec2(0, 8));
    for (int i = 0; i < Tab_COUNT; ++i)
    {
        ImGui::SetCursorPosX(0);
        if (TabButton(names[i], g.tab == i, &mins[i]))
            g.tab = i;
    }

    float target_y = mins[g.tab].y;
    if (ind_y < 0.f)
        ind_y = target_y;
    ind_y = Damp(ind_y, target_y, 16.f);

    dl->ChannelsSetCurrent(0);
    ImVec2 wp = ImGui::GetWindowPos();
    float w = ImGui::GetWindowSize().x;
    dl->AddRectFilled(ImVec2(wp.x, ind_y), ImVec2(wp.x + w, ind_y + 34.f), IM_COL32(255, 255, 255, 18));
    dl->AddRectFilled(ImVec2(wp.x, ind_y), ImVec2(wp.x + 2.f, ind_y + 34.f), IM_COL32(255, 255, 255, 255));
    dl->ChannelsMerge();

    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

static void DrawPage(float width, float height)
{
    static int shown = -1;
    static float fade = 1.f;
    static float slide = 0.f;
    if (shown != g.tab)
    {
        shown = g.tab;
        fade = 0.f;
        slide = 16.f;
    }
    fade = Damp(fade, 1.f, 12.f);
    slide = Damp(slide, 0.f, 14.f);

    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kCard);
    ImGui::BeginChild("##page", ImVec2(width, height), ImGuiChildFlags_None);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, fade);
    ImGui::SetCursorPos(ImVec2(18, 14 + slide));
    ImGui::BeginGroup();
    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - 18.f);
    if (g.tab == Tab_Legit) PageLegit();
    else if (g.tab == Tab_Rage) PageRage();
    else if (g.tab == Tab_Visuals) PageVisuals();
    else if (g.tab == Tab_Misc) PageMisc();
    else if (g.tab == Tab_Skins) PageSkins();
    else PageConfig();
    ImGui::PopItemWidth();
    ImGui::EndGroup();
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

int main(int, char**)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    g_dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    if (g_dpi < 1.f) g_dpi = 1.f;

    const int W = (int)(720 * g_dpi);
    const int H = (int)(460 * g_dpi);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(0, 0, 0));
    wc.lpszClassName = L"NORTHLINE";
    ::RegisterClassExW(&wc);

    int sx = ::GetSystemMetrics(SM_CXSCREEN);
    int sy = ::GetSystemMetrics(SM_CYSCREEN);
    g_hwnd = ::CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"NORTHLINE", WS_POPUP,
        (sx - W) / 2, (sy - H) / 2, W, H, nullptr, nullptr, wc.hInstance, nullptr);

    COLORREF chrome = RGB(0, 0, 0);
    int corner = DWMWCP_ROUND;
    ::DwmSetWindowAttribute(g_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    ::DwmSetWindowAttribute(g_hwnd, DWMWA_BORDER_COLOR, &chrome, sizeof(chrome));
    ::DwmSetWindowAttribute(g_hwnd, DWMWA_CAPTION_COLOR, &chrome, sizeof(chrome));

    if (!CreateDeviceD3D(g_hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(g_hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(g_hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    ApplyStyle();

    g_font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.f * g_dpi);
    g_bold = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 16.f * g_dpi);
    if (!g_font) g_font = io.Fonts->AddFontDefault();
    if (!g_bold) g_bold = g_font;

    ImGui_ImplWin32_Init(g_hwnd);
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

        TickWindow();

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

        if (g_font) ImGui::PushFont(g_font);

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, kBg);
        ImGui::Begin("##app", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        TitleBar();
        const float gap = 15.f;
        const float top = 42.f + gap;
        float body_h = io.DisplaySize.y - top - gap;
        if (body_h < 40.f) body_h = 40.f;
        ImGui::SetCursorPos(ImVec2(gap, top));
        DrawSidebar(body_h);
        ImGui::SameLine(0.f, gap);
        float page_w = ImGui::GetContentRegionAvail().x - gap;
        if (page_w < 40.f) page_w = 40.f;
        DrawPage(page_w, body_h);
        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        if (g_font) ImGui::PopFont();

        ImGui::Render();
        const float clear[4] = { kBg.x, kBg.y, kBg.z, 1.f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        HRESULT hr = g_pSwapChain->Present(1, 0);
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    ::DestroyWindow(g_hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL level;
    const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &level, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &level, &g_pd3dDeviceContext);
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
    ID3D11Texture2D* back = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&back));
    g_pd3dDevice->CreateRenderTargetView(back, nullptr, &g_mainRenderTargetView);
    back->Release();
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
        if (wParam != SIZE_MINIMIZED)
        {
            g_ResizeWidth = (UINT)LOWORD(lParam);
            g_ResizeHeight = (UINT)HIWORD(lParam);
        }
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
