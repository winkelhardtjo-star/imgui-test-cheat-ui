# NORTHLINE — ImGui visual test menu

Standalone Win32 + DirectX 11 window. Dark sidebar, cards, toggles, filled sliders, and four themes (**Winter** is the default, plus Midnight, Aurora, Ember).

Every control is local to this window. It does not attach to, read, or modify any other program.

## ImGui files to add

Clone current Dear ImGui (1.91 or newer):

```
git clone https://github.com/ocornut/imgui.git
```

Add to the Visual Studio project:

- `imgui.cpp`
- `imgui_draw.cpp`
- `imgui_tables.cpp`
- `imgui_widgets.cpp`
- `backends/imgui_impl_win32.cpp`
- `backends/imgui_impl_dx11.cpp`

Include directories:

```
path\to\imgui
path\to\imgui\backends
```

## Visual Studio 2022 (x64)

1. Empty C++ project, platform **x64**.
2. Add `main.cpp` and the ImGui sources above.
3. For every `.cpp`: C/C++ → Precompiled Headers → **Not Using Precompiled Headers**.
4. Linker → Advanced → **Entry Point** stays empty.
5. `main.cpp` already links `d3d11.lib`, `d3dcompiler.lib`, and `dxgi.lib` and sets the Windows entry point.

Build and run. **Insert** hides and shows the menu.

## If the linker says `unresolved external symbol main`

`main.cpp` has to be part of the project and must not be empty. Do not type `main` into Linker → Advanced → Entry Point.
