# NORTHLINE

One window. The menu **is** the `.exe` window — there is no second panel sitting inside a white Windows frame.

Dark feature list: Legit, Rage, Visuals, Misc, Skins, Config. Tabs, switches, profiles, and the window size ease instead of snapping. Yellow makes the window small, green makes it large, red closes it. The three buttons sit on the right.

Switches only change this window.

## Build (Visual Studio 2022, x64)

Clone current Dear ImGui (1.91+):

```
git clone https://github.com/ocornut/imgui.git
```

Add these files plus `main.cpp`:

- `imgui.cpp`
- `imgui_draw.cpp`
- `imgui_tables.cpp`
- `imgui_widgets.cpp`
- `backends/imgui_impl_win32.cpp`
- `backends/imgui_impl_dx11.cpp`

Include paths: the `imgui` folder and `imgui/backends`.

For every `.cpp`: C/C++ → Precompiled Headers → **Not Using Precompiled Headers**.

Linker → Advanced → Entry Point: leave empty.

Build. The output is `NORTHLINE.exe`.
