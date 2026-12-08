# NORTHLINE

One window. The menu **is** the `.exe` window — there is no second panel sitting inside a white Windows frame.

Dark, macOS Settings style: sidebar, colored icons, grouped rows, switches, slim sliders. Red / yellow / green buttons close, minimize, and snap the window back to size. Drag empty sidebar space to move it.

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
