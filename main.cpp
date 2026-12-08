// NORTHLINE
// One window. The menu is the window, not a panel inside another window.
// Standalone .exe. Controls stay on this window only.

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <tchar.h>
#include <cstdio>
#include <cstring>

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

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static ImFont* g_font = nullptr;
static ImFont* g_font_sm = nullptr;
static ImFont* g_font_title = nullptr;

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

struct State
{
    int page = Page_Stats;
    bool godmode = false;
    bool no_fall = true;
    float heal = 100.f;
    bool stamina = true;
    float walk = 1.4f;
    float run = 2.2f;
    float crouch = 1.1f;
    bool jumps = false;
    bool tumble = true;
    bool boxes = true;
    bool names = true;
    bool bars = false;
    bool glow = false;
    float fov = 90.f;
    bool strength = false;
    bool range = false;
    int weather = 1;
    float day = 18.f;
    float fog = 0.25f;
};

static State g;

static const ImVec4 kBg(0.110f, 0.110f, 0.118f, 1.f);       // #1C1C1E
static const ImVec4 kSide(0.086f, 0.086f, 0.094f, 1.f);     // slightly darker
static const ImVec4 kCard(0.173f, 0.173f, 0.180f, 1.f);     // #2C2C2E
static const ImVec4 kText(0.96f, 0.96f, 0.97f, 1.f);
static const ImVec4 kMuted(0.557f, 0.557f, 0.576f, 1.f);    // #8E8E93
static const ImVec4 kBlue(0.039f, 0.518f, 1.000f, 1.f);     // #0A84FF
static const ImVec4 kLine(1.f, 1.f, 1.f, 0.08f);
static const ImVec4 kTrack(1.f, 1.f, 1.f, 0.10f);

static ImU32 U32(const ImVec4& c, float a = 1.f)
{
    ImVec4 v = c;
    v.w *= a;
    return ImGui::ColorConvertFloat4ToU32(v);
}

static void ApplyStyle()
{
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(0, 0);
    s.FramePadding = ImVec2(12, 8);
    s.ItemSpacing = ImVec2(10, 8);
    s.WindowRounding = 0.f;
    s.ChildRounding = 12.f;
    s.FrameRounding = 8.f;
    s.GrabRounding = 8.f;
    s.PopupRounding = 12.f;
    s.WindowBorderSize = 0.f;
    s.ChildBorderSize = 0.f;
    s.FrameBorderSize = 0.f;
    s.ScrollbarSize = 10.f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kMuted;
    c[ImGuiCol_WindowBg] = kBg;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = kCard;
    c[ImGuiCol_Border] = kLine;
    c[ImGuiCol_FrameBg] = kTrack;
    c[ImGuiCol_FrameBgHovered] = ImVec4(kBlue.x, kBlue.y, kBlue.z, 0.25f);
    c[ImGuiCol_FrameBgActive] = ImVec4(kBlue.x, kBlue.y, kBlue.z, 0.40f);
    c[ImGuiCol_Button] = ImVec4(kBlue.x, kBlue.y, kBlue.z, 0.16f);
    c[ImGuiCol_ButtonHovered] = ImVec4(kBlue.x, kBlue.y, kBlue.z, 0.28f);
    c[ImGuiCol_ButtonActive] = kBlue;
    c[ImGuiCol_Header] = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_HeaderHovered] = ImVec4(1, 1, 1, 0.08f);
    c[ImGuiCol_HeaderActive] = kBlue;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.18f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1, 1, 1, 0.28f);
    c[ImGuiCol_SliderGrab] = ImVec4(1, 1, 1, 1);
    c[ImGuiCol_SliderGrabActive] = kBlue;
    c[ImGuiCol_Separator] = kLine;
}

static void Glyph(ImDrawList* dl, int kind, ImVec2 c, ImU32 col)
{
    if (kind == Page_Stats)
    {
        dl->AddRectFilled(ImVec2(c.x - 6, c.y + 1), ImVec2(c.x - 3.2f, c.y + 6), col, 1.f);
        dl->AddRectFilled(ImVec2(c.x - 1.4f, c.y - 4), ImVec2(c.x + 1.4f, c.y + 6), col, 1.f);
        dl->AddRectFilled(ImVec2(c.x + 3.2f, c.y - 1), ImVec2(c.x + 6, c.y + 6), col, 1.f);
    }
    else if (kind == Page_Movement)
        dl->AddTriangleFilled(ImVec2(c.x, c.y - 6), ImVec2(c.x - 5.5f, c.y + 4.5f), ImVec2(c.x + 5.5f, c.y + 4.5f), col);
    else if (kind == Page_Vision)
    {
        dl->AddCircle(c, 6.f, col, 20, 1.5f);
        dl->AddCircleFilled(c, 2.f, col);
    }
    else if (kind == Page_World)
        dl->AddCircleFilled(c, 6.f, col);
    else if (kind == Page_Inventory)
        dl->AddRect(ImVec2(c.x - 6, c.y - 4.5f), ImVec2(c.x + 6, c.y + 5.5f), col, 1.5f, 0, 1.5f);
    else
    {
        dl->AddCircle(c, 6.f, col, 18, 1.5f);
        dl->AddCircleFilled(c, 1.7f, col);
    }
}

static void TrafficLights()
{
    ImGui::Dummy(ImVec2(0, 6));
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##lights", ImVec2(70, 22));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 cols[3] = {
        IM_COL32(255, 95, 87, 255),
        IM_COL32(254, 188, 46, 255),
        IM_COL32(40, 200, 64, 255)
    };
    for (int i = 0; i < 3; ++i)
    {
        ImVec2 c(p.x + 8.f + i * 20.f, p.y + 11.f);
        dl->AddCircleFilled(c, 6.5f, cols[i]);
        if (ImGui::IsMouseHoveringRect(ImVec2(c.x - 8, c.y - 8), ImVec2(c.x + 8, c.y + 8)) && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            if (i == 0)
                ::PostQuitMessage(0);
            else if (i == 1)
                ::ShowWindow(g_hwnd, SW_MINIMIZE);
            else
            {
                RECT r;
                ::GetWindowRect(g_hwnd, &r);
                int w = 1080, h = 700;
                int x = r.left + ((r.right - r.left) - w) / 2;
                int y = r.top + ((r.bottom - r.top) - h) / 2;
                ::SetWindowPos(g_hwnd, nullptr, x, y, w, h, SWP_NOZORDER);
            }
        }
    }
}

static bool SidebarItem(int page, const char* label, const ImVec4& badge)
{
    ImGui::PushID(page);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    const float h = 36.f;
    bool clicked = ImGui::InvisibleButton("##nav", ImVec2(w, h));
    bool on = g.page == page;
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (on)
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(10, 132, 255, 38), 8.f);
    else if (hov)
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 14), 8.f);

    ImVec2 bmin(p.x + 8.f, p.y + 6.f);
    ImVec2 bmax(p.x + 30.f, p.y + 30.f);
    dl->AddRectFilled(bmin, bmax, U32(badge), 6.f);
    Glyph(dl, page, ImVec2((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f), IM_COL32(255, 255, 255, 245));
    dl->AddText(ImVec2(p.x + 38.f, p.y + 9.f), on ? U32(kText) : U32(ImVec4(0.82f, 0.82f, 0.84f, 1.f)), label);
    ImGui::PopID();
    return clicked;
}

static void DrawToggle(ImDrawList* dl, ImVec2 p, bool on)
{
    const float w = 42.f, h = 26.f;
    ImU32 bg = on ? U32(kBlue) : IM_COL32(120, 120, 128, 90);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bg, h * 0.5f);
    float x = on ? p.x + w - h + 2.f : p.x + 2.f;
    dl->AddCircleFilled(ImVec2(x + 11.f, p.y + h * 0.5f), 10.f, IM_COL32(255, 255, 255, 255));
}

static void ToggleRow(const char* label, const char* desc, bool* v)
{
    ImGui::PushID(label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = (desc && desc[0]) ? 54.f : 44.f;
    if (ImGui::InvisibleButton("##row", ImVec2(w, h)))
        *v = !*v;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (ImGui::IsItemHovered())
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 10), 8.f);
    float ty = desc && desc[0] ? p.y + 8.f : p.y + 12.f;
    dl->AddText(ImVec2(p.x + 14.f, ty), U32(kText), label);
    if (desc && desc[0])
    {
        if (g_font_sm) ImGui::PushFont(g_font_sm);
        dl->AddText(ImVec2(p.x + 14.f, p.y + 28.f), U32(kMuted), desc);
        if (g_font_sm) ImGui::PopFont();
    }
    DrawToggle(dl, ImVec2(p.x + w - 56.f, p.y + (h - 26.f) * 0.5f), *v);
    ImGui::PopID();
}

static void Hairline()
{
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x + 14.f, p.y), ImVec2(p.x + w, p.y), U32(kLine), 1.f);
    ImGui::Dummy(ImVec2(w, 1.f));
}

static void ValueRow(const char* label, float* v, float mn, float mx, const char* fmt)
{
    ImGui::PushID(label);
    ImGui::Dummy(ImVec2(0, 2));
    char buf[32];
    std::snprintf(buf, sizeof(buf), fmt, *v);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(buf).x - 14.f;
    ImGui::SetCursorPosX(right);
    ImGui::TextColored(kBlue, "%s", buf);

    ImVec2 p = ImGui::GetCursorScreenPos();
    p.x += 14.f;
    float w = ImGui::GetContentRegionAvail().x - 28.f;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    ImGui::InvisibleButton("##sl", ImVec2(w, 22.f));
    if (ImGui::IsItemActive())
    {
        float u = (ImGui::GetIO().MousePos.x - p.x) / w;
        if (u < 0.f) u = 0.f;
        if (u > 1.f) u = 1.f;
        *v = mn + (mx - mn) * u;
    }
    float u = (mx == mn) ? 0.f : (*v - mn) / (mx - mn);
    if (u < 0.f) u = 0.f;
    if (u > 1.f) u = 1.f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float y = p.y + 8.f;
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w, y + 5.f), U32(kTrack), 3.f);
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w * u, y + 5.f), U32(kBlue), 3.f);
    dl->AddCircleFilled(ImVec2(p.x + w * u, y + 2.5f), 8.f, IM_COL32(255, 255, 255, 255));
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::PopID();
}

static void Group(const char* title)
{
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 16.f);
    if (g_font_sm) ImGui::PushFont(g_font_sm);
    ImGui::TextColored(kMuted, "%s", title);
    if (g_font_sm) ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kCard);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 12.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 6));
    ImGui::BeginChild(title, ImVec2(0, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
}

static void EndGroup()
{
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

static bool SoftButton(const char* label)
{
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14, 7));
    ImGui::PushStyleColor(ImGuiCol_Text, kBlue);
    bool hit = ImGui::Button(label);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return hit;
}

static void PageStats()
{
    Group("HEALTH");
    ToggleRow("Godmode", "Preview switch. Nothing outside this window changes.", &g.godmode);
    Hairline();
    ToggleRow("No fall damage", nullptr, &g.no_fall);
    Hairline();
    ValueRow("Heal amount", &g.heal, 1.f, 100.f, "%.0f");
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    if (SoftButton("Heal to max"))
        g.heal = 100.f;
    ImGui::Dummy(ImVec2(0, 8));
    EndGroup();
}

static void PageMovement()
{
    Group("MOVEMENT");
    ToggleRow("Infinite stamina", nullptr, &g.stamina);
    Hairline();
    ValueRow("Walk", &g.walk, 0.5f, 4.f, "%.1f");
    Hairline();
    ValueRow("Run", &g.run, 0.5f, 6.f, "%.1f");
    Hairline();
    ValueRow("Crouch", &g.crouch, 0.5f, 3.f, "%.1f");
    Hairline();
    ToggleRow("Infinite jumps", nullptr, &g.jumps);
    Hairline();
    ToggleRow("Keep balance", "Don't tumble", &g.tumble);
    EndGroup();
}

static void PageVision()
{
    Group("VISION");
    ToggleRow("Boxes", nullptr, &g.boxes);
    Hairline();
    ToggleRow("Names", nullptr, &g.names);
    Hairline();
    ToggleRow("Health bars", nullptr, &g.bars);
    Hairline();
    ToggleRow("Item glow", nullptr, &g.glow);
    Hairline();
    ValueRow("Field of view", &g.fov, 60.f, 120.f, "%.0f");
    EndGroup();
}

static void PageWorld()
{
    const char* weather[] = { "Clear", "Snow", "Blizzard", "Fog", "Night" };
    Group("WORLD");
    ToggleRow("High strength", nullptr, &g.strength);
    Hairline();
    ToggleRow("Long reach", nullptr, &g.range);
    Hairline();
    ValueRow("Time of day", &g.day, 0.f, 24.f, "%.0f");
    Hairline();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    ImGui::TextUnformatted("Weather");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(160.f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 174.f);
    ImGui::Combo("##weather", &g.weather, weather, IM_ARRAYSIZE(weather));
    ImGui::Dummy(ImVec2(0, 4));
    Hairline();
    ValueRow("Fog", &g.fog, 0.f, 1.f, "%.2f");
    EndGroup();
}

static void PageInventory()
{
    Group("KITS");
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    const char* kits[] = { "Med kit", "Flare", "Lockpick", "Ration" };
    for (int i = 0; i < 4; ++i)
    {
        if (SoftButton(kits[i])) {}
        if (i != 3) ImGui::SameLine();
    }
    ImGui::Dummy(ImVec2(0, 10));
    EndGroup();
}

static void PageSettings()
{
    Group("THIS WINDOW");
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 28.f);
    ImGui::TextColored(kMuted, "NORTHLINE.exe is the whole app. This is one window, not a menu floating inside another one. Switches only change what you see here.");
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.f);
    if (SoftButton("Reset"))
    {
        int page = g.page;
        g = State();
        g.page = page;
    }
    ImGui::SameLine();
    if (SoftButton("Quit"))
        ::PostQuitMessage(0);
    ImGui::Dummy(ImVec2(0, 10));
    EndGroup();
}

static void DrawSidebar()
{
    static const char* names[] = { "Stats", "Movement", "Vision", "World", "Inventory", "Settings" };
    static const ImVec4 badges[] = {
        ImVec4(0.04f, 0.52f, 1.00f, 1.f),
        ImVec4(1.00f, 0.58f, 0.00f, 1.f),
        ImVec4(0.75f, 0.35f, 0.95f, 1.f),
        ImVec4(0.20f, 0.78f, 0.72f, 1.f),
        ImVec4(0.96f, 0.32f, 0.42f, 1.f),
        ImVec4(0.56f, 0.56f, 0.58f, 1.f)
    };

    ImGui::PushStyleColor(ImGuiCol_ChildBg, kSide);
    ImGui::BeginChild("##side", ImVec2(232.f, 0.f), ImGuiChildFlags_None);
    ImGui::SetCursorPos(ImVec2(14, 10));
    ImGui::BeginGroup();
    TrafficLights();
    ImGui::Dummy(ImVec2(0, 16));
    if (g_font_title) ImGui::PushFont(g_font_title);
    ImGui::SetCursorPosX(18);
    ImGui::TextUnformatted("Northline");
    if (g_font_title) ImGui::PopFont();
    ImGui::SetCursorPosX(18);
    if (g_font_sm) ImGui::PushFont(g_font_sm);
    ImGui::TextColored(kMuted, "Preview");
    if (g_font_sm) ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 14));
    ImGui::SetCursorPosX(10);
    ImGui::BeginGroup();
    for (int i = 0; i < Page_COUNT; ++i)
    {
        ImGui::SetCursorPosX(10);
        if (SidebarItem(i, names[i], badges[i]))
            g.page = i;
        ImGui::Dummy(ImVec2(0, 2));
    }
    ImGui::EndGroup();
    ImGui::EndGroup();

    // Drag the window from empty sidebar space.
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered())
    {
        ReleaseCapture();
        ::SendMessage(g_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

static void DrawContent()
{
    static const char* titles[] = { "Stats", "Movement", "Vision", "World", "Inventory", "Settings" };
    ImGui::BeginChild("##main", ImVec2(0, 0), ImGuiChildFlags_None);
    ImGui::SetCursorPos(ImVec2(28, 22));
    if (g_font_title) ImGui::PushFont(g_font_title);
    ImGui::TextUnformatted(titles[g.page]);
    if (g_font_title) ImGui::PopFont();

    ImGui::SetCursorPosX(28);
    float width = ImGui::GetContentRegionAvail().x - 28.f;
    if (width > 560.f) width = 560.f;
    ImGui::BeginChild("##col", ImVec2(width, 0), ImGuiChildFlags_None);
    if (g.page == Page_Stats) PageStats();
    else if (g.page == Page_Movement) PageMovement();
    else if (g.page == Page_Vision) PageVision();
    else if (g.page == Page_World) PageWorld();
    else if (g.page == Page_Inventory) PageInventory();
    else PageSettings();
    ImGui::EndChild();
    ImGui::EndChild();
}

int main(int, char**)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    if (dpi < 1.f) dpi = 1.f;

    const int W = (int)(1080 * dpi);
    const int H = (int)(700 * dpi);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(28, 28, 30));
    wc.lpszClassName = L"NORTHLINE";
    ::RegisterClassExW(&wc);

    int sx = ::GetSystemMetrics(SM_CXSCREEN);
    int sy = ::GetSystemMetrics(SM_CYSCREEN);
    g_hwnd = ::CreateWindowExW(
        WS_EX_APPWINDOW,
        wc.lpszClassName,
        L"NORTHLINE",
        WS_POPUP,
        (sx - W) / 2, (sy - H) / 2, W, H,
        nullptr, nullptr, wc.hInstance, nullptr);

    COLORREF chrome = RGB(28, 28, 30);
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

    g_font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 17.f * dpi);
    g_font_sm = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 13.f * dpi);
    g_font_title = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf", 26.f * dpi);
    if (!g_font)
        g_font = io.Fonts->AddFontDefault();
    if (!g_font_sm)
        g_font_sm = g_font;
    if (!g_font_title)
        g_font_title = g_font;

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

        if (g_font)
            ImGui::PushFont(g_font);

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, kBg);
        ImGui::Begin("##app", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        DrawSidebar();
        ImGui::SameLine(0.f, 0.f);
        DrawContent();
        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();

        if (g_font)
            ImGui::PopFont();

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

    UINT flags = 0;
    D3D_FEATURE_LEVEL level;
    const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &level, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &level, &g_pd3dDeviceContext);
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
