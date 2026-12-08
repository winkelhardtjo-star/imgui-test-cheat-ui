# ImGui TEST Cheat-Style UI

Clean test UI built with Dear ImGui that *looks* like a typical cheat menu.
**No actual functionality** — all checkboxes, sliders, etc. are dummy variables. Purely for testing the look and feel.

## What you need to add from ImGui

1. Clone or download Dear ImGui:
   ```
   git clone https://github.com/ocornut/imgui.git
   ```

2. From the `imgui/` folder, add these source files to your project:
   - `imgui.cpp`
   - `imgui_draw.cpp`
   - `imgui_tables.cpp`
   - `imgui_widgets.cpp`
   - `imgui_demo.cpp` (optional, not required here)

3. From `imgui/backends/`, add:
   - `imgui_impl_glfw.cpp`
   - `imgui_impl_opengl3.cpp`
   - And their corresponding headers (`imgui_impl_glfw.h`, `imgui_impl_opengl3.h`)

4. Make sure the ImGui include path is set so `#include "imgui.h"` works.

## Dependencies

- **GLFW3** (windowing)
- **OpenGL** (rendering)

### On Windows (recommended quick setup)

- Download prebuilt GLFW from https://www.glfw.org/download.html or use vcpkg:
  ```
  vcpkg install glfw3
  ```
- Link against `glfw3.lib`, `opengl32.lib`
- Include directories: ImGui folder + ImGui/backends + GLFW include

### On Linux

```bash
sudo apt install libglfw3-dev libgl1-mesa-dev
```

### Example CMakeLists.txt (optional)

You can create a simple CMakeLists.txt if you prefer:

```cmake
cmake_minimum_required(VERSION 3.10)
project(imgui-test-ui)

set(CMAKE_CXX_STANDARD 17)

# ImGui sources
set(IMGUI_DIR "path/to/imgui")
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

add_executable(test-ui main.cpp ${IMGUI_SOURCES})
target_include_directories(test-ui PRIVATE ${IMGUI_DIR} ${IMGUI_DIR}/backends)

find_package(glfw3 REQUIRED)
find_package(OpenGL REQUIRED)
target_link_libraries(test-ui glfw OpenGL::GL)
```

## Building manually (Visual Studio / etc.)

1. Create a new empty C++ project.
2. Add `main.cpp`.
3. Add all the ImGui .cpp files listed above.
4. Add include directories for ImGui and GLFW.
5. Link GLFW and OpenGL libraries.
6. Build as a Windows application (or console if you want the console window).

## Running

Just run the .exe. You'll get a dark-themed window with tabs:
- Aimbot
- Visuals
- Misc
- Settings

Everything is non-functional by design — perfect for testing UI layout and style.

## Customization

Tweak the colors in the style setup section of `main.cpp` to match whatever look you want.

Enjoy your clean TEST UI!
