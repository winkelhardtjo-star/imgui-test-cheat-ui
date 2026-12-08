#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <string>

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main(int, char**)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    // GL 3.0 + GLSL 130
    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(800, 600, "TEST UI - Cheat Style", nullptr, nullptr);
    if (window == nullptr)
        return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable vsync

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Optional docking

    // Setup Dear ImGui style - dark cheat-like
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 5.0f;
    style.FrameRounding = 3.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.06f, 0.06f, 0.94f);
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    style.Colors[ImGuiCol_Header] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(0.00f, 0.80f, 0.20f, 1.00f); // Green accent like cheats
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.00f, 0.70f, 0.20f, 1.00f);

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Dummy variables for the UI (do nothing)
    static bool aimbot_enabled = false;
    static bool esp_enabled = false;
    static float aim_fov = 90.0f;
    static float aim_smooth = 5.0f;
    static int aim_bone = 0;
    static bool triggerbot = false;
    static bool no_recoil = false;
    static bool bhop = false;
    static float esp_distance = 300.0f;
    static ImVec4 accent_color = ImVec4(0.0f, 0.8f, 0.2f, 1.0f);

    // Main loop
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Cheat-style menu
        ImGui::SetNextWindowSize(ImVec2(450, 500), ImGuiCond_FirstUseEver);
        ImGui::Begin("TEST CHEAT UI", nullptr, ImGuiWindowFlags_NoCollapse);

        if (ImGui::BeginTabBar("MainTabs"))
        {
            // Aimbot Tab
            if (ImGui::BeginTabItem("Aimbot"))
            {
                ImGui::Checkbox("Enable Aimbot", &aimbot_enabled);
                ImGui::SliderFloat("FOV", &aim_fov, 1.0f, 180.0f, "%.1f");
                ImGui::SliderFloat("Smooth", &aim_smooth, 1.0f, 20.0f, "%.1f");
                const char* bones[] = { "Head", "Neck", "Chest", "Stomach" };
                ImGui::Combo("Target Bone", &aim_bone, bones, IM_ARRAYSIZE(bones));
                ImGui::Checkbox("Triggerbot", &triggerbot);
                ImGui::Checkbox("No Recoil", &no_recoil);
                ImGui::Separator();
                ImGui::TextColored(accent_color, "Status: %s", aimbot_enabled ? "ACTIVE" : "OFF");
                ImGui::EndTabItem();
            }

            // Visuals Tab
            if (ImGui::BeginTabItem("Visuals"))
            {
                ImGui::Checkbox("Enable ESP", &esp_enabled);
                ImGui::SliderFloat("Max Distance", &esp_distance, 50.0f, 1000.0f, "%.0f");
                ImGui::Checkbox("Box ESP", &esp_enabled); // Reuse for demo
                ImGui::Checkbox("Name ESP", &esp_enabled);
                ImGui::Checkbox("Health Bar", &esp_enabled);
                ImGui::ColorEdit3("Accent Color", (float*)&accent_color);
                ImGui::Separator();
                ImGui::Text("All visuals are purely visual for this TEST.");
                ImGui::EndTabItem();
            }

            // Misc Tab
            if (ImGui::BeginTabItem("Misc"))
            {
                ImGui::Checkbox("Bunny Hop", &bhop);
                ImGui::Checkbox("Radar Hack", &bhop);
                ImGui::Checkbox("Speed Hack", &bhop);
                ImGui::Separator();
                ImGui::Text("This is a clean TEST UI.");
                ImGui::Text("Nothing is hooked or functional.");
                ImGui::TextDisabled("Build your own logic if needed.");
                ImGui::EndTabItem();
            }

            // Settings Tab
            if (ImGui::BeginTabItem("Settings"))
            {
                ImGui::Text("ImGui Version: %s", ImGui::GetVersion());
                ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);
                if (ImGui::Button("Unload"))
                    glfwSetWindowShouldClose(window, true);
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();

        // Rendering
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.08f, 0.08f, 0.08f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
