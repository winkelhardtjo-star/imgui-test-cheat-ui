# Mrlmzxy

The `.exe` opens on a key screen. **Keys** creates a 28-letter key for 1, 7, 30, or 90 days, or Lifetime, and saves it next to the exe as `mrlmzxy.keys`. The login shows how long is left. **Open** runs the injection screen. At 100% it sparkles, then the menu opens. Config has themes: Mono, Rose (ASCII rose), Christmas and Ice (snow), Midnight, Amber.

Dark feature list: Legit, Rage, Visuals, Misc, Skins, Config. Green is on the left of the window buttons and fills the screen. Yellow shrinks the window down to the taskbar. Red, on the far right, closes it. Configs save next to the exe as `mrlmzxy.cfgs`. The page sits 4px from the right edge.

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

Build. The output is `Mrlmzxy.exe`.
