// CatHub: installs CatEngine versions and opens projects with them.
#include "CatHub/Hub.h"
#include "CatHub/HubUI.h"
#include "CatHub/Theme.h"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <nfd.hpp>

#include <cstdio>

int main() {
  glfwSetErrorCallback([](int code, const char *message) { std::fprintf(stderr, "GLFW %d: %s\n", code, message); });
  if (!glfwInit())
    return 1;
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  GLFWwindow *window = glfwCreateWindow(1200, 760, "CatHub", nullptr, nullptr);
  if (!window) {
    glfwTerminate();
    return 1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);
  NFD::Init();

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  static const std::string ini = (CatHub::ConfigDirectory() / "Window.ini").string();
  std::error_code ec;
  CatHub::fs::create_directories(CatHub::ConfigDirectory(), ec);
  io.IniFilename = ini.c_str();
  CatHub::Theme::LoadFonts();
  CatHub::Theme::Apply();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init("#version 330");

  {
    CatHub::Hub hub;
    CatHub::HubUI ui(hub);
    while (!glfwWindowShouldClose(window)) {
      // (Redrawn on input, or often enough to show background work.)
      glfwWaitEventsTimeout(hub.Busy() || hub.FetchingReleases() ? 0.05 : 0.5);
      ImGui_ImplOpenGL3_NewFrame();
      ImGui_ImplGlfw_NewFrame();
      ImGui::NewFrame();
      ui.Draw();
      ImGui::Render();
      int w, h;
      glfwGetFramebufferSize(window, &w, &h);
      glViewport(0, 0, w, h);
      glClearColor(CatHub::Theme::kBackground.x, CatHub::Theme::kBackground.y, CatHub::Theme::kBackground.z, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT);
      ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
      glfwSwapBuffers(window);
    }
  } // (waits for an install that's still going)

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  NFD::Quit();
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
