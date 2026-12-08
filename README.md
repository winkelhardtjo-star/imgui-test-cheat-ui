# ImGui TEST Cheat-Style UI (Win32 + DirectX11)

Clean test UI that *looks* like a typical cheat menu.  
**No actual functionality** — all checkboxes/sliders are dummy variables.

This version uses **only Dear ImGui + Windows SDK** (no GLFW, no extra libraries).  
Perfect for Visual Studio 2022.

## What you need from ImGui

1. Download ImGui:
   ```
   git clone https://github.com/ocornut/imgui.git
   ```

2. Add these files to your Visual Studio project:
   - `imgui.cpp`
   - `imgui_draw.cpp`
   - `imgui_tables.cpp`
   - `imgui_widgets.cpp`
   - `backends/imgui_impl_win32.cpp`
   - `backends/imgui_impl_dx11.cpp`

3. Include directories (Project → Properties → C/C++ → General → Additional Include Directories):
   ```
   path\to\imgui
   path\to\imgui\backends
   ```

## Visual Studio 2022 Setup (x64)

1. Create a new **Empty Project** (C++) and set platform to **x64**.
2. Add `main.cpp` + the ImGui `.cpp` files listed above.
3. Set the include paths (see above).
4. Linker → Input → Additional Dependencies, add:
   ```
   d3d11.lib
   d3dcompiler.lib
   dxgi.lib
   ```
   (These come with the Windows SDK that Visual Studio installs.)

5. Build → Run.

That's it. No GLFW, no OpenGL, nothing else.

## Result

A dark-themed window with tabs:
- Aimbot
- Visuals
- Misc
- Settings

Everything is non-functional by design.

## Notes

- Subsystem: Windows (not Console) if you want no console window.  
  (Project → Properties → Linker → System → SubSystem = Windows)
- You can change colors in the style section of `main.cpp`.


## Linker error: unresolved external symbol main

`main.cpp` must contain `int main`. The repo file is the full program.

In Visual Studio 2022:

1. `main.cpp` is in Solution Explorer and **Excluded From Build** is No.
2. Every `.cpp` (yours and ImGui): C/C++ → Precompiled Headers → **Not Using Precompiled Headers**.
3. Linker → Advanced → **Entry Point** is empty. Do not type `main`.
4. The source already has:

```cpp
#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
```

That tells the linker to start at `main` with no console window.
