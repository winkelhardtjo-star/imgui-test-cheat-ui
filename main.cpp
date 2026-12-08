#define _CRT_SECURE_NO_WARNINGS
// Mrlmzxy

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <tchar.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <ctime>
#include <cstdlib>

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

static ImU32 U32(const ImVec4& c, float a = 1.f)
{
    ImVec4 v = c;
    v.w *= a;
    return ImGui::ColorConvertFloat4ToU32(v);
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
    char clantag[32] = "Mrlmzxy";

    int knife = 0;
    int glove = 0;
    int agent = 0;
    float wear = 0.01f;
    int seed = 1;

    int config = 0;
};

static UI g;

static ImVec4 kBg(0.00f, 0.00f, 0.00f, 1.f);
static ImVec4 kSide(0.09f, 0.09f, 0.09f, 1.f);
static ImVec4 kCard(0.09f, 0.09f, 0.09f, 1.f);
static ImVec4 kText(1.00f, 1.00f, 1.00f, 1.f);
static ImVec4 kMuted(0.62f, 0.62f, 0.62f, 1.f);
static ImVec4 kGreen(1.00f, 1.00f, 1.00f, 1.f);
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
    c[ImGuiCol_SliderGrab] = kGreen;
    c[ImGuiCol_SliderGrabActive] = kGreen;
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

static bool g_min_anim = false;
static float g_mx = 0.f, g_my = 0.f, g_mw = 0.f, g_mh = 0.f;
static float g_mtx = 0.f, g_mty = 0.f, g_mtw = 0.f, g_mth = 0.f;
static RECT g_min_restore = {};

static void BeginMinimizeAnim()
{
    if (g_min_anim)
        return;
    g_sizing = false;
    RECT wr;
    ::GetWindowRect(g_hwnd, &wr);
    g_min_restore = g_full ? g_before_full : wr;
    g_full = false;
    g_mx = (float)wr.left;
    g_my = (float)wr.top;
    g_mw = (float)(wr.right - wr.left);
    g_mh = (float)(wr.bottom - wr.top);

    HMONITOR mon = ::MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    int bottom = ::GetSystemMetrics(SM_CYSCREEN);
    int cx = (wr.left + wr.right) / 2;
    if (::GetMonitorInfoW(mon, &mi))
    {
        bottom = mi.rcMonitor.bottom;
        cx = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
    }
    g_mtw = 96.f;
    g_mth = 28.f;
    g_mtx = (float)cx - g_mtw * 0.5f;
    g_mty = (float)bottom - 18.f;
    g_min_anim = true;
}

static void TickMinimize()
{
    if (!g_min_anim)
        return;
    g_mx = Damp(g_mx, g_mtx, 11.f);
    g_my = Damp(g_my, g_mty, 11.f);
    g_mw = Damp(g_mw, g_mtw, 12.f);
    g_mh = Damp(g_mh, g_mth, 12.f);
    int x = (int)(g_mx + 0.5f);
    int y = (int)(g_my + 0.5f);
    int w = (int)(g_mw + 0.5f);
    int h = (int)(g_mh + 0.5f);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    ::SetWindowPos(g_hwnd, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    if (fabsf(g_mw - g_mtw) < 2.f && fabsf(g_mh - g_mth) < 2.f && fabsf(g_my - g_mty) < 3.f)
    {
        g_min_anim = false;
        int rw = g_min_restore.right - g_min_restore.left;
        int rh = g_min_restore.bottom - g_min_restore.top;
        if (rw < 200) rw = (int)(720 * g_dpi);
        if (rh < 200) rh = (int)(460 * g_dpi);
        ::ShowWindow(g_hwnd, SW_HIDE);
        ::SetWindowPos(g_hwnd, nullptr, g_min_restore.left, g_min_restore.top, rw, rh, SWP_NOZORDER | SWP_NOACTIVATE);
        ::ShowWindow(g_hwnd, SW_MINIMIZE);
    }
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
    ImGui::TextUnformatted("Mrlmzxy");
    if (g_bold) ImGui::PopFont();

    // Right side: green, yellow, red.
    const float r = 7.f;
    const float cy = wp.y + bar * 0.5f;
    const float x0 = wp.x + ws.x - 28.f;
    ImVec2 centers[3] = {
        ImVec2(x0 - 48.f, cy),
        ImVec2(x0 - 24.f, cy),
        ImVec2(x0, cy)
    };
    const ImU32 cols[3] = {
        IM_COL32(40, 200, 64, 255),
        IM_COL32(254, 188, 46, 255),
        IM_COL32(255, 95, 87, 255)
    };
    const char* tips[3] = { "Full screen", "Taskbar", "Close" };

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
            if (i == 0) ToggleFullscreen();
            else if (i == 1) BeginMinimizeAnim();
            else ::PostQuitMessage(0);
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
    ImU32 on = U32(kGreen);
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

struct Profile
{
    char name[32];
    UI state;
    ImVec4 bg, card, text, accent;
};

static Profile g_profiles[12];
static int g_profile_count = 0;
static char g_new_name[32] = "";

static void CaptureColors(Profile* p)
{
    p->bg = kBg;
    p->card = kCard;
    p->text = kText;
    p->accent = kGreen;
}

static void ApplyColors(const Profile* p)
{
    kBg = p->bg;
    kCard = p->card;
    kText = p->text;
    kGreen = p->accent;
    kBg.w = kCard.w = kText.w = kGreen.w = 1.f;
}

static void CaptureProfile(Profile* p)
{
    p->state = g;
    CaptureColors(p);
}

static void ApplyProfile(int index)
{
    if (index < 0 || index >= g_profile_count)
        return;
    int tab = g.tab;
    g = g_profiles[index].state;
    g.tab = tab;
    g.config = index;
    ApplyColors(&g_profiles[index]);
}

static void VisualsPreset(UI* s)
{
    s->box = s->corner = s->name = s->health = s->armor = s->weapon = s->ammo = true;
    s->skeleton = s->snap = s->glow = s->chams = s->radar = true;
    s->bomb = s->dropped = s->grenades = s->night = true;
}

static void ConfigPath(char* out, int n)
{
    ::GetModuleFileNameA(nullptr, out, n);
    char* slash = std::strrchr(out, '\\');
    if (!slash)
        slash = std::strrchr(out, '/');
    if (slash)
        std::strcpy(slash + 1, "mrlmzxy.cfgs");
    else
        std::strcpy(out, "mrlmzxy.cfgs");
}

static void WriteProfile(FILE* f, const Profile& p)
{
    const UI& u = p.state;
    std::fprintf(f, "%s\n", p.name);
    std::fprintf(f,
        "%d %d %d %.4f %.4f %d %d %.4f %.4f %d %.4f %d %d %d %d %d %.4f %.4f "
        "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %.4f "
        "%d %d %d %d %d %d %d %.4f %.4f %d %d %d %d %d %.4f "
        "%.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n",
        u.tab, (int)u.legit, u.legit_bone, u.legit_fov, u.legit_smooth, (int)u.rcs, (int)u.trigger, u.rcs_x, u.rcs_y, (int)u.rage, u.trigger_delay,
        (int)u.autofire, (int)u.silent, (int)u.autostop, (int)u.body_aim, (int)u.box, u.hitchance, u.mindmg,
        (int)u.corner, (int)u.name, (int)u.health, (int)u.armor, (int)u.weapon, (int)u.ammo, (int)u.skeleton, (int)u.snap,
        (int)u.glow, (int)u.chams, (int)u.radar, (int)u.bomb, (int)u.dropped, (int)u.grenades, (int)u.night, u.view_fov,
        (int)u.bhop, (int)u.strafe, (int)u.faststop, (int)u.noflash, (int)u.nosmoke, (int)u.third, (int)u.hitmarker, u.third_dist, u.viewmodel,
        u.hitsound, u.knife, u.glove, u.agent, u.seed, u.wear,
        p.bg.x, p.bg.y, p.bg.z, p.card.x, p.card.y, p.card.z, p.text.x, p.text.y, p.text.z, p.accent.x, p.accent.y, p.accent.z);
    std::fprintf(f, "%s\n", u.clantag[0] ? u.clantag : "-");
}

static bool ReadProfile(FILE* f, Profile* p)
{
    char line[1024];
    if (!std::fgets(line, sizeof(line), f))
        return false;
    line[std::strcspn(line, "\r\n")] = 0;
    std::snprintf(p->name, sizeof(p->name), "%s", line[0] ? line : "Config");
    if (!std::fgets(line, sizeof(line), f))
        return false;
    UI& u = p->state;
    int legit = 0, bone = 0, rcs = 0, trigger = 0, rage = 0, autofire = 0, silent = 0, autostop = 0, body = 0;
    int box = 0, corner = 0, name = 0, health = 0, armor = 0, weapon = 0, ammo = 0, skeleton = 0, snap = 0;
    int glow = 0, chams = 0, radar = 0, bomb = 0, dropped = 0, grenades = 0, night = 0;
    int bhop = 0, strafe = 0, faststop = 0, noflash = 0, nosmoke = 0, third = 0, hitmarker = 0;
    int tab = 0;
    if (std::sscanf(line,
        "%d %d %d %f %f %d %d %f %f %d %f %d %d %d %d %d %f %f "
        "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %f "
        "%d %d %d %d %d %d %d %f %f %d %d %d %d %d %f "
        "%f %f %f %f %f %f %f %f %f %f %f %f",
        &tab, &legit, &bone, &u.legit_fov, &u.legit_smooth, &rcs, &trigger, &u.rcs_x, &u.rcs_y, &rage, &u.trigger_delay,
        &autofire, &silent, &autostop, &body, &box, &u.hitchance, &u.mindmg,
        &corner, &name, &health, &armor, &weapon, &ammo, &skeleton, &snap,
        &glow, &chams, &radar, &bomb, &dropped, &grenades, &night, &u.view_fov,
        &bhop, &strafe, &faststop, &noflash, &nosmoke, &third, &hitmarker, &u.third_dist, &u.viewmodel,
        &u.hitsound, &u.knife, &u.glove, &u.agent, &u.seed, &u.wear,
        &p->bg.x, &p->bg.y, &p->bg.z, &p->card.x, &p->card.y, &p->card.z, &p->text.x, &p->text.y, &p->text.z, &p->accent.x, &p->accent.y, &p->accent.z) < 61)
        return false;
    u.tab = tab;
    u.legit = legit; u.legit_bone = bone; u.rcs = rcs; u.trigger = trigger; u.rage = rage;
    u.autofire = autofire; u.silent = silent; u.autostop = autostop; u.body_aim = body; u.box = box;
    u.corner = corner; u.name = name; u.health = health; u.armor = armor; u.weapon = weapon; u.ammo = ammo;
    u.skeleton = skeleton; u.snap = snap; u.glow = glow; u.chams = chams; u.radar = radar; u.bomb = bomb;
    u.dropped = dropped; u.grenades = grenades; u.night = night;
    u.bhop = bhop; u.strafe = strafe; u.faststop = faststop; u.noflash = noflash; u.nosmoke = nosmoke;
    u.third = third; u.hitmarker = hitmarker;
    p->bg.w = p->card.w = p->text.w = p->accent.w = 1.f;
    if (!std::fgets(line, sizeof(line), f))
        return false;
    line[std::strcspn(line, "\r\n")] = 0;
    std::snprintf(u.clantag, sizeof(u.clantag), "%s", std::strcmp(line, "-") == 0 ? "" : line);
    return true;
}

static void SaveProfiles()
{
    char path[MAX_PATH];
    ConfigPath(path, MAX_PATH);
    FILE* f = std::fopen(path, "w");
    if (!f)
        return;
    std::fprintf(f, "NL2 %d\n", g_profile_count);
    for (int i = 0; i < g_profile_count; ++i)
        WriteProfile(f, g_profiles[i]);
    std::fclose(f);
}

static void SeedProfiles()
{
    g_profile_count = 2;
    std::snprintf(g_profiles[0].name, 32, "Default");
    CaptureProfile(&g_profiles[0]);
    g_profiles[1] = g_profiles[0];
    std::snprintf(g_profiles[1].name, 32, "Visuals");
    VisualsPreset(&g_profiles[1].state);
    g.config = 0;
}

static void LoadProfiles()
{
    SeedProfiles();
    char path[MAX_PATH];
    ConfigPath(path, MAX_PATH);
    FILE* f = std::fopen(path, "r");
    if (!f)
        return;
    char head[64];
    int count = 0;
    if (!std::fgets(head, sizeof(head), f) || std::sscanf(head, "NL2 %d", &count) != 1 || count < 1 || count > 12)
    {
        std::fclose(f);
        return;
    }
    Profile temp[12];
    int got = 0;
    for (int i = 0; i < count; ++i)
    {
        if (!ReadProfile(f, &temp[i]))
            break;
        ++got;
    }
    std::fclose(f);
    if (got < 1)
        return;
    for (int i = 0; i < got; ++i)
        g_profiles[i] = temp[i];
    g_profile_count = got;
    ApplyProfile(0);
}

static void PageConfig()
{
    Section("PROFILES");
    for (int i = 0; i < g_profile_count; ++i)
    {
        ImGui::PushID(i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        bool hit = ImGui::InvisibleButton("##cfg", ImVec2(w, 30.f));
        if (hit)
            ApplyProfile(i);
        float* t = Anim(ImGui::GetItemID(), g.config == i ? 1.f : 0.f);
        *t = Damp(*t, g.config == i ? 1.f : 0.f, 14.f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (*t > 0.01f)
            dl->AddRectFilled(p, ImVec2(p.x + w, p.y + 30.f), U32(kGreen, 0.16f * *t), 5.f);
        dl->AddText(ImVec2(p.x + 10.f, p.y + 6.f), LerpU32(IM_COL32(170, 170, 170, 255), U32(kText), *t), g_profiles[i].name);
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, 6));
    if (ImGui::Button("Save", ImVec2(88, 0)) && g.config >= 0 && g.config < g_profile_count)
    {
        char keep[32];
        std::snprintf(keep, sizeof(keep), "%s", g_profiles[g.config].name);
        CaptureProfile(&g_profiles[g.config]);
        std::snprintf(g_profiles[g.config].name, 32, "%s", keep);
        SaveProfiles();
    }
    ImGui::SameLine();
    if (ImGui::Button("Delete", ImVec2(88, 0)) && g_profile_count > 1 && g.config >= 0 && g.config < g_profile_count)
    {
        for (int i = g.config; i < g_profile_count - 1; ++i)
            g_profiles[i] = g_profiles[i + 1];
        --g_profile_count;
        if (g.config >= g_profile_count)
            g.config = g_profile_count - 1;
        ApplyProfile(g.config);
        SaveProfiles();
    }
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::SetNextItemWidth(-88.f);
    ImGui::InputTextWithHint("##new", "New config name", g_new_name, sizeof(g_new_name));
    ImGui::SameLine();
    if (ImGui::Button("Create", ImVec2(80, 0)) && g_new_name[0] && g_profile_count < 12)
    {
        int slot = g_profile_count++;
        std::snprintf(g_profiles[slot].name, 32, "%s", g_new_name);
        CaptureProfile(&g_profiles[slot]);
        g.config = slot;
        g_new_name[0] = 0;
        SaveProfiles();
    }
    ImGui::TextColored(kMuted, "Click a config to load it. Visuals turns every ESP row on.");

    Section("COLORS");
    ImGui::SetNextItemWidth(-1.f);
    ImGui::ColorEdit3("Background", &kBg.x);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::ColorEdit3("Panels", &kCard.x);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::ColorEdit3("Text", &kText.x);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::ColorEdit3("Accent", &kGreen.x);
    ImGui::TextColored(kMuted, "Save stores these colors in the selected config.");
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
    dl->AddRectFilled(ImVec2(wp.x, ind_y), ImVec2(wp.x + w, ind_y + 34.f), U32(kGreen, 0.14f));
    dl->AddRectFilled(ImVec2(wp.x, ind_y), ImVec2(wp.x + 2.f, ind_y + 34.f), U32(kGreen));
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

enum Front { Front_Login, Front_Desk, Front_Time, Front_Inject, Front_Menu };
static Front g_front = Front_Login;

struct AccessKey
{
    char code[32];
    char tag[32];
    char plan[8];
    long long activated;
    long long expires;
    int revoked;
};

static AccessKey g_keys[24];
static int g_key_count = 0;
static int g_session = -1;
static char g_key_input[80] = "";
static char g_key_tag[32] = "";
static int g_key_plan = 1;
static char g_key_msg[96] = "";
static char g_made[48] = "";
static float g_inject = 0.f;
static float g_inject_hold = 0.f;

static const char* kPlanIds[] = { "1", "7", "30", "90", "life" };
static const char* kPlanNames[] = { "1 day", "7 days", "30 days", "90 days", "Lifetime" };

static void AccessPath(char* out, int n)
{
    ::GetModuleFileNameA(nullptr, out, n);
    char* slash = std::strrchr(out, '\\');
    if (!slash) slash = std::strrchr(out, '/');
    if (slash) std::strcpy(slash + 1, "mrlmzxy.keys");
    else std::strcpy(out, "mrlmzxy.keys");
}

static void OnlyLetters(char* dst, int n, const char* src)
{
    int j = 0;
    for (int i = 0; src[i] && j < n - 1; ++i)
    {
        char c = src[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c >= 'A' && c <= 'Z') dst[j++] = c;
    }
    dst[j] = 0;
}

static void PrettyKey(const char* code, char* out, int n)
{
    int j = 0;
    for (int i = 0; code[i] && j < n - 1; ++i)
    {
        if (i && (i % 4) == 0 && j < n - 1) out[j++] = '-';
        out[j++] = code[i];
    }
    out[j] = 0;
}

static const char* PlanName(const char* plan)
{
    for (int i = 0; i < 5; ++i)
        if (std::strcmp(plan, kPlanIds[i]) == 0) return kPlanNames[i];
    return plan;
}

static void RemainText(const AccessKey& k, char* out, int n)
{
    if (std::strcmp(k.plan, "life") == 0 || k.expires <= 0)
    {
        std::snprintf(out, n, "Lifetime");
        return;
    }
    long long left = k.expires - (long long)std::time(nullptr);
    if (left <= 0)
    {
        std::snprintf(out, n, "Expired");
        return;
    }
    long long hours = (left + 3599) / 3600;
    if (hours >= 48) std::snprintf(out, n, "%lld days left", (left + 86399) / 86400);
    else if (hours >= 24) std::snprintf(out, n, "1 day left");
    else if (hours >= 2) std::snprintf(out, n, "%lld hours left", hours);
    else std::snprintf(out, n, "%lld min left", (left + 59) / 60);
}

static void SaveAccess()
{
    char path[MAX_PATH];
    AccessPath(path, MAX_PATH);
    FILE* f = std::fopen(path, "w");
    if (!f) return;
    std::fprintf(f, "NK1 %d\n", g_key_count);
    for (int i = 0; i < g_key_count; ++i)
    {
        const AccessKey& k = g_keys[i];
        std::fprintf(f, "%s %s %lld %lld %d %s\n",
            k.code, k.plan, k.activated, k.expires, k.revoked, k.tag[0] ? k.tag : "-");
    }
    std::fclose(f);
}

static void LoadAccess()
{
    g_key_count = 0;
    char path[MAX_PATH];
    AccessPath(path, MAX_PATH);
    FILE* f = std::fopen(path, "r");
    if (!f) return;
    char line[256];
    int count = 0;
    if (!std::fgets(line, sizeof(line), f) || std::sscanf(line, "NK1 %d", &count) != 1)
    {
        std::fclose(f);
        return;
    }
    if (count > 24) count = 24;
    for (int i = 0; i < count; ++i)
    {
        if (!std::fgets(line, sizeof(line), f)) break;
        AccessKey k = {};
        char tag[32] = "-";
        if (std::sscanf(line, "%31s %7s %lld %lld %d %31s",
            k.code, k.plan, &k.activated, &k.expires, &k.revoked, tag) < 5)
            continue;
        std::snprintf(k.tag, sizeof(k.tag), "%s", std::strcmp(tag, "-") == 0 ? "" : tag);
        g_keys[g_key_count++] = k;
    }
    std::fclose(f);
}

static void MakeCode(char* out)
{
    static const char* letters = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    std::srand((unsigned)std::time(nullptr) ^ (unsigned)::GetTickCount());
    for (int i = 0; i < 28; ++i)
        out[i] = letters[std::rand() % 24];
    out[28] = 0;
}

static void CreateAccess()
{
    if (g_key_count >= 24)
    {
        std::snprintf(g_key_msg, sizeof(g_key_msg), "Key list is full");
        return;
    }
    AccessKey& k = g_keys[g_key_count];
    std::memset(&k, 0, sizeof(k));
    MakeCode(k.code);
    std::snprintf(k.plan, sizeof(k.plan), "%s", kPlanIds[g_key_plan]);
    std::snprintf(k.tag, sizeof(k.tag), "%s", g_key_tag);
    g_key_count++;
    PrettyKey(k.code, g_made, sizeof(g_made));
    std::snprintf(g_key_msg, sizeof(g_key_msg), "Created");
    g_key_tag[0] = 0;
    SaveAccess();
}

static bool LoginAccess()
{
    char typed[32];
    OnlyLetters(typed, sizeof(typed), g_key_input);
    if (std::strlen(typed) < 24 || std::strlen(typed) > 30)
    {
        std::snprintf(g_key_msg, sizeof(g_key_msg), "Key should be 24 to 30 letters");
        return false;
    }
    for (int i = 0; i < g_key_count; ++i)
    {
        if (std::strcmp(g_keys[i].code, typed) != 0) continue;
        if (g_keys[i].revoked)
        {
            std::snprintf(g_key_msg, sizeof(g_key_msg), "This key was revoked");
            return false;
        }
        if (g_keys[i].activated == 0)
        {
            g_keys[i].activated = (long long)std::time(nullptr);
            if (std::strcmp(g_keys[i].plan, "life") == 0) g_keys[i].expires = 0;
            else
            {
                int days = std::atoi(g_keys[i].plan);
                if (days < 1) days = 1;
                g_keys[i].expires = g_keys[i].activated + (long long)days * 86400;
            }
            SaveAccess();
        }
        if (g_keys[i].expires > 0 && g_keys[i].expires <= (long long)std::time(nullptr))
        {
            std::snprintf(g_key_msg, sizeof(g_key_msg), "This key has expired");
            return false;
        }
        g_session = i;
        g_key_msg[0] = 0;
        return true;
    }
    std::snprintf(g_key_msg, sizeof(g_key_msg), "That key does not exist");
    return false;
}

static void BeginCard(const char* id, float w, float h)
{
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float x = (avail.x - w) * 0.5f;
    float y = (avail.y - h) * 0.42f;
    if (x < 8.f) x = 8.f;
    if (y < 8.f) y = 8.f;
    ImGui::SetCursorPosX(x);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + y);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22, 20));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kCard);
    ImGui::BeginChild(id, ImVec2(w, h), ImGuiChildFlags_AlwaysUseWindowPadding);
}

static void EndCard()
{
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

static void DrawLogin()
{
    BeginCard("##login", 420.f, 280.f);
    if (g_bold) ImGui::PushFont(g_bold);
    ImGui::TextUnformatted("Enter your key");
    if (g_bold) ImGui::PopFont();
    ImGui::TextColored(kMuted, "28 letters. The clock starts the first time it is used.");
    ImGui::Dummy(ImVec2(0, 10));
    ImGui::SetNextItemWidth(-1.f);
    ImGui::InputText("##key", g_key_input, sizeof(g_key_input));
    if (g_key_msg[0]) ImGui::TextWrapped("%s", g_key_msg);
    ImGui::Dummy(ImVec2(0, 8));
    if (ImGui::Button("Continue", ImVec2(-1.f, 32.f)))
    {
        if (LoginAccess()) g_front = Front_Time;
    }
    if (ImGui::Button("Keys", ImVec2(-1.f, 28.f)))
    {
        g_key_msg[0] = 0;
        g_front = Front_Desk;
    }
    EndCard();
}

static void DrawDesk()
{
    BeginCard("##desk", 460.f, 420.f);
    if (g_bold) ImGui::PushFont(g_bold);
    ImGui::TextUnformatted("Keys");
    if (g_bold) ImGui::PopFont();
    ImGui::TextColored(kMuted, "Create a key, then use it on the login screen.");
    ImGui::Dummy(ImVec2(0, 6));
    for (int i = 0; i < 5; ++i)
    {
        if (i) ImGui::SameLine();
        if (ImGui::Button(kPlanNames[i], ImVec2(0, 0))) g_key_plan = i;
    }
    ImGui::TextColored(kMuted, "Selected: %s", kPlanNames[g_key_plan]);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::InputTextWithHint("##tag", "Tag", g_key_tag, sizeof(g_key_tag));
    if (ImGui::Button("Create key", ImVec2(140, 30))) CreateAccess();
    ImGui::SameLine();
    if (ImGui::Button("Back", ImVec2(80, 30))) g_front = Front_Login;
    if (g_made[0]) ImGui::TextWrapped("%s", g_made);
    if (g_key_msg[0]) ImGui::TextColored(kMuted, "%s", g_key_msg);
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::BeginChild("##keylist", ImVec2(0, 0));
    for (int i = 0; i < g_key_count; ++i)
    {
        char pretty[48];
        PrettyKey(g_keys[i].code, pretty, sizeof(pretty));
        ImGui::PushID(i);
        ImGui::TextWrapped("%s", pretty);
        ImGui::TextColored(kMuted, "%s%s%s", PlanName(g_keys[i].plan),
            g_keys[i].tag[0] ? "  " : "", g_keys[i].tag);
        if (!g_keys[i].revoked && ImGui::SmallButton("Revoke"))
        {
            g_keys[i].revoked = 1;
            SaveAccess();
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    ImGui::EndChild();
    EndCard();
}

static void DrawTimeLeft()
{
    BeginCard("##time", 420.f, 240.f);
    char left[64] = "Lifetime";
    if (g_session >= 0) RemainText(g_keys[g_session], left, sizeof(left));
    ImGui::TextColored(kMuted, "KEY ACCEPTED");
    if (g_bold) ImGui::PushFont(g_bold);
    ImGui::SetWindowFontScale(1.8f);
    ImGui::TextUnformatted(left);
    ImGui::SetWindowFontScale(1.f);
    if (g_bold) ImGui::PopFont();
    if (g_session >= 0)
        ImGui::TextColored(kMuted, "%s", PlanName(g_keys[g_session].plan));
    ImGui::Dummy(ImVec2(0, 12));
    if (ImGui::Button("Open", ImVec2(-1.f, 32.f)))
    {
        g_inject = 0.f;
        g_inject_hold = 0.f;
        g_front = Front_Inject;
    }
    EndCard();
}

static void DrawInject()
{
    float dt = ImGui::GetIO().DeltaTime;
    if (dt > 0.05f) dt = 0.05f;
    if (g_inject < 1.f)
        g_inject += dt * (g_inject < 0.86f ? 0.20f : 0.55f);
    else
    {
        g_inject = 1.f;
        g_inject_hold += dt;
        if (g_inject_hold > 0.55f)
        {
            g_inject_hold = 0.f;
            g_front = Front_Menu;
        }
    }
    if (g_inject > 1.f) g_inject = 1.f;
    int pct = (int)(g_inject * 100.f + 0.5f);
    if (pct > 100) pct = 100;

    const char* step = "Opening module";
    if (g_inject >= 0.92f) step = "Injection";
    else if (g_inject >= 0.68f) step = "Mapping image";
    else if (g_inject >= 0.38f) step = "Resolving imports";

    ImVec2 wp = ImGui::GetWindowPos();
    ImVec2 ws = ImGui::GetWindowSize();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float t = (float)ImGui::GetTime();

    float x0 = wp.x + 56.f;
    float x1 = wp.x + ws.x - 56.f;
    float y0 = wp.y + 78.f;
    if (x1 < x0 + 220.f) x1 = x0 + 220.f;

    dl->AddRect(ImVec2(x0 - 18.f, y0 - 18.f), ImVec2(x1 + 18.f, y0 + 168.f), IM_COL32(255, 255, 255, 28), 10.f);

    ImGui::SetCursorScreenPos(ImVec2(x0, y0));
    ImGui::TextColored(kMuted, "MRLMZXY");
    if (g_bold) ImGui::PushFont(g_bold);
    ImGui::SetWindowFontScale(2.1f);
    ImGui::TextUnformatted("Injection");
    ImGui::SetWindowFontScale(1.f);
    if (g_bold) ImGui::PopFont();

    ImGui::TextColored(kMuted, "%s", step);
    float pulse = 0.55f + 0.45f * sinf(t * 6.f);
    ImGui::SameLine();
    ImVec2 dots = ImGui::GetCursorScreenPos();
    for (int i = 0; i < 4; ++i)
    {
        float a = (i == (int)(t * 3.f) % 4) ? pulse : 0.22f;
        dl->AddCircleFilled(ImVec2(dots.x + 6.f + i * 11.f, dots.y + 8.f), 2.2f, IM_COL32(255, 255, 255, (int)(255 * a)));
    }
    ImGui::Dummy(ImVec2(48, 14));
    ImGui::Dummy(ImVec2(0, 16));

    ImVec2 bar = ImGui::GetCursorScreenPos();
    float bw = x1 - x0;
    float bh = 4.f;
    dl->AddRectFilled(bar, ImVec2(bar.x + bw, bar.y + bh), IM_COL32(38, 38, 38, 255), 2.f);
    float fw = bw * g_inject;
    if (fw > 1.f)
    {
        dl->AddRectFilled(bar, ImVec2(bar.x + fw, bar.y + bh), IM_COL32(244, 244, 244, 255), 2.f);
        float shim = fmodf(t * 0.45f, 1.f);
        float sx = bar.x + fw * shim;
        float sw = 36.f;
        if (sx + sw > bar.x + fw) sw = bar.x + fw - sx;
        if (sw > 4.f)
            dl->AddRectFilled(ImVec2(sx, bar.y - 1.f), ImVec2(sx + sw, bar.y + bh + 1.f), IM_COL32(255, 255, 255, 90), 2.f);
    }
    ImGui::Dummy(ImVec2(bw, 14));

    const char* stages[] = { "Module", "Imports", "Image", "Entry" };
    float col = bw / 4.f;
    ImVec2 row = ImGui::GetCursorScreenPos();
    for (int i = 0; i < 4; ++i)
    {
        bool on = g_inject >= (i * 0.24f);
        ImU32 colr = on ? IM_COL32(244, 244, 244, 255) : IM_COL32(90, 90, 90, 255);
        dl->AddRectFilled(ImVec2(row.x + i * col, row.y + 4.f), ImVec2(row.x + i * col + 7.f, row.y + 11.f), colr, 1.f);
        dl->AddText(ImVec2(row.x + i * col + 12.f, row.y), colr, stages[i]);
    }
    char num[8];
    std::snprintf(num, sizeof(num), "%d%%", pct);
    ImVec2 ns = ImGui::CalcTextSize(num);
    if (g_bold) ImGui::PushFont(g_bold);
    dl->AddText(ImVec2(x1 - ns.x, row.y - 28.f), IM_COL32(244, 244, 244, 255), num);
    if (g_bold) ImGui::PopFont();
}

static void DrawFront()
{
    if (g_front == Front_Login) DrawLogin();
    else if (g_front == Front_Desk) DrawDesk();
    else if (g_front == Front_Time) DrawTimeLeft();
    else if (g_front == Front_Inject) DrawInject();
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
    wc.lpszClassName = L"Mrlmzxy";
    ::RegisterClassExW(&wc);

    int sx = ::GetSystemMetrics(SM_CXSCREEN);
    int sy = ::GetSystemMetrics(SM_CYSCREEN);
    g_hwnd = ::CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"Mrlmzxy", WS_POPUP,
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
    LoadProfiles();
    LoadAccess();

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
        TickMinimize();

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
        if (g_front != Front_Menu)
        {
            DrawFront();
        }
        else
        {
        const float gap = 15.f;
        const float top = 42.f + gap;
        float body_h = io.DisplaySize.y - top - gap;
        if (body_h < 40.f) body_h = 40.f;
        ImGui::SetCursorPos(ImVec2(gap, top));
        DrawSidebar(body_h);
        ImGui::SameLine(0.f, gap);
        float page_w = ImGui::GetContentRegionAvail().x - 4.f;
        if (page_w < 40.f) page_w = 40.f;
        DrawPage(page_w, body_h);
        }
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
