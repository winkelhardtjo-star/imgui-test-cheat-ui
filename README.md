# NORTHLINE

The `.exe` opens on a key screen. **Keys** creates a 28-letter key for 1, 7, 30, or 90 days, or Lifetime, and saves it next to the exe as `northline.keys`. The login shows how long is left. **Open** plays a fake injection bar, then the menu. Nothing is attached to another program.

Dark feature list: Legit, Rage, Visuals, Misc, Skins, Config. Green is on the left of the window buttons and fills the screen. Yellow shrinks the window down to the taskbar. Red, on the far right, closes it. Configs save next to the exe: click one to load it, Visuals checks every ESP row, and Colors changes the black-and-white theme. The page sits 4px from the right edge.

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
