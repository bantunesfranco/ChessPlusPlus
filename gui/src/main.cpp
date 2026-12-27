// Opens the window. Usage: chess-gui [engine programs to offer...]
//
// --screenshot FILE SECONDS runs without showing a window, for checking how it looks.
#include <algorithm>
#include <array>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <unistd.h>

#define GLFW_INCLUDE_GLEXT
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "App.hpp"

namespace fs = std::filesystem;

namespace {

/// Look for something next to the program and in every directory above it
fs::path find_upwards(const fs::path& wanted) {
    for (fs::path dir = fs::read_symlink("/proc/self/exe").parent_path(); ; dir = dir.parent_path()) {
        if (fs::exists(dir / wanted)) return dir / wanted;
        if (dir == dir.parent_path()) return {};
    }
}

std::vector<fs::path> find_engines() {
    std::vector<fs::path> engines;
    for (const char* build : {"build/release/bin/chess-uci", "build/debug/bin/chess-uci"})
        if (const fs::path path = find_upwards(build); !path.empty()) engines.push_back(path);

    // Older versions to compare with, sorted by name
    std::vector<fs::path> saved;
    if (const fs::path directory = find_upwards("engines"); fs::is_directory(directory))
        for (const auto& entry : fs::directory_iterator(directory))
            if (entry.is_regular_file() && access(entry.path().c_str(), X_OK) == 0) saved.push_back(entry.path());
    std::ranges::sort(saved);
    engines.insert(engines.end(), saved.begin(), saved.end());
    return engines;
}

ImTextureID load_texture(const fs::path& path) {
    int width = 0, height = 0;
    unsigned char* pixels = stbi_load(path.c_str(), &width, &height, nullptr, 4);
    if (!pixels) throw std::runtime_error("Cannot load " + path.string());
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);
    return (ImTextureID)texture;
}

std::array<ImTextureID, 12> load_pieces() {
    const fs::path directory = find_upwards("assets/pieces");
    if (directory.empty()) throw std::runtime_error("Cannot find the piece images in assets/pieces");
    std::array<ImTextureID, 12> textures{};
    for (int i = 0; i < 12; ++i) {
        const std::string name = std::string(i < 6 ? "w" : "b") + "pnbrqk"[i % 6] + ".png";
        textures[i] = load_texture(directory / name);
    }
    return textures;
}

void save_screenshot(const std::string& path, const int width, const int height) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    stbi_flip_vertically_on_write(1);
    if (!stbi_write_png(path.c_str(), width, height, 3, pixels.data(), width * 3))
        throw std::runtime_error("Cannot write " + path);
}

void run(const std::vector<std::string>& arguments) {
    std::string screenshot;
    double screenshot_time = 0;
    std::vector<fs::path> engines;
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (arguments[i] == "--screenshot" && i + 2 < arguments.size()) {
            screenshot = arguments[i + 1];
            screenshot_time = std::atof(arguments[i + 2].c_str());
            i += 2;
        } else {
            engines.emplace_back(arguments[i]);
        }
    }
    const std::vector<fs::path> found = find_engines();
    engines.insert(engines.end(), found.begin(), found.end());

    glfwSetErrorCallback([](int, const char* text) { std::cerr << "GLFW: " << text << std::endl; });
    if (!glfwInit()) throw std::runtime_error("Cannot open a window: is a display available?");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, screenshot.empty());
    const float scale = std::max(ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()), 1.0f);
    GLFWwindow* window = glfwCreateWindow((int)(1180 * scale), (int)(780 * scale), "chess++", nullptr, nullptr);
    if (!window) throw std::runtime_error("Cannot create a window with OpenGL 3.3");
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // nothing worth remembering
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(scale);
    style.FontSizeBase = 16;
    style.FontScaleDpi = scale;
    style.FrameRounding = 4 * scale;
    ImGui::GetIO().Fonts->AddFontDefaultVector();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    {
        App app(load_pieces(), engines);
        while (!glfwWindowShouldClose(window)) {
            // Wake up now and then even without input, because engines have news
            glfwWaitEventsTimeout(1.0 / 30);
            app.update();

            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            app.draw();
            ImGui::Render();

            int width = 0, height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            glViewport(0, 0, width, height);
            glClearColor(0.1f, 0.1f, 0.1f, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            if (!screenshot.empty() && glfwGetTime() >= screenshot_time) {
                save_screenshot(screenshot, width, height);
                break;
            }
            glfwSwapBuffers(window);
        }
    }  // stops the engines

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
}

}  // namespace

int main(const int argc, char** argv) {
    std::signal(SIGPIPE, SIG_IGN);  // a crashed engine must not take the window with it
    try {
        run({argv + 1, argv + argc});
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
