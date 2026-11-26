// main.cpp - window, GPU and input plumbing. Everything the app does
// lives in coach/app.*; this file only feeds it a window, a renderer and
// input events.

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "app/paths.h"
#include "coach/app.h"
#include "gpu/gpu_context.h"
#include "ui/ui_renderer.h"
#include "window/window.h"

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <unistd.h>
#elif !defined(_WIN32)
#include <unistd.h>
#endif

namespace {

// The bundled fonts are found via a relative path (src/assets/fonts/...),
// so the working directory must be the executable's. Returns that directory.
std::string ChdirToExecutableDir() {
    std::string dir;
#if defined(_WIN32)
    wchar_t path[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len == MAX_PATH) return "";
    std::wstring wdir(path, len);
    size_t slash = wdir.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return "";
    SetCurrentDirectoryW(wdir.substr(0, slash).c_str());
#elif defined(__APPLE__)
    char path[4096];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0) return "";
    dir = path;
    size_t slash = dir.find_last_of('/');
    if (slash == std::string::npos) return "";
    dir = dir.substr(0, slash);
    if (chdir(dir.c_str()) != 0) { /* best-effort */ }
#else
    char path[4096];
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (len <= 0) return "";
    path[len] = '\0';
    dir = path;
    size_t slash = dir.find_last_of('/');
    if (slash == std::string::npos) return "";
    dir = dir.substr(0, slash);
    if (chdir(dir.c_str()) != 0) { /* best-effort */ }
#endif
    return dir;
}

}  // namespace

int main() {
    const std::string exe_dir = ChdirToExecutableDir();

    coach::WindowConfig window_config;
    window_config.title = "Communication Coach";
    window_config.width = 1360;
    window_config.height = 820;

    coach::Window window(window_config);
    coach::GpuContext gpu;
    coach::UiRenderer ui;
    coach::coach::AppCore app;
    coach::UiInput input;

    if (!window.Create()) {
        std::fprintf(stderr, "Failed to create window\n");
        return 1;
    }
    window.SetMinSize(720, 480);

    // Framebuffer pixels per logical pixel (2.0 on HiDPI). All layout is in logical pixels.
    auto display_scale = [&window]() {
        int win_w = 0, win_h = 0;
        glfwGetWindowSize(window.handle(), &win_w, &win_h);
        uint32_t fb_w = 0, fb_h = 0;
        window.GetFramebufferSize(&fb_w, &fb_h);
        if (win_w <= 0 || fb_w == 0) return 1.0f;
        return std::clamp(static_cast<float>(fb_w) / static_cast<float>(win_w), 1.0f, 3.0f);
    };

    uint32_t fb_width = 0, fb_height = 0;
    window.GetFramebufferSize(&fb_width, &fb_height);
    if (!gpu.Create(window.handle(), fb_width, fb_height)) {
        std::fprintf(stderr, "GPU setup failed: %s\n", gpu.last_error().c_str());
        return 1;
    }
    if (!ui.Create(gpu.device(), gpu.queue(), gpu.surface_format(), display_scale(), coach::FontPaths{})) {
        std::fprintf(stderr, "UI setup failed: %s\n", ui.last_error().c_str());
        return 1;
    }

    // Opens the database, restores the window layout, connects to Ollama, starts the voice engine.
    if (!app.Init(coach::app::DataDir(), exe_dir)) {
        std::fprintf(stderr, "The app could not start (see the message above).\n");
        return 1;
    }

    window.on_resize = [&gpu](uint32_t width, uint32_t height) { gpu.Resize(width, height); };

    window.on_mouse_move = [&input](double x, double y) {
        input.mouse_x = static_cast<float>(x);
        input.mouse_y = static_cast<float>(y);
    };

    window.on_mouse_button = [&input](int button, int action) {
        if (button != GLFW_MOUSE_BUTTON_LEFT) return;
        if (action == GLFW_PRESS) {
            input.mouse_down = true;
            input.pressed = true;
        } else if (action == GLFW_RELEASE) {
            if (input.mouse_down) input.clicked = true;
            input.mouse_down = false;
        }
    };

    double pending_wheel_dy = 0.0;
    window.on_scroll = [&pending_wheel_dy](double dx, double dy) {
        (void)dx;
        pending_wheel_dy += dy;  // several wheel events can land in one frame
    };

    // Typed characters go to whichever text box has focus (a composer, a name field, a dialog).
    window.on_char = [&app](unsigned int codepoint) {
        if (auto* box = app.Focus()) box->FeedChar(codepoint);
    };

    window.on_key = [&window, &app](int key, int action, int mods) {
        if (action != GLFW_PRESS && action != GLFW_REPEAT) return;
        const bool press = action == GLFW_PRESS;
        const bool ctrl = (mods & GLFW_MOD_CONTROL) != 0;
        const bool shift = (mods & GLFW_MOD_SHIFT) != 0;

        // ---- App shortcuts ----
        if (press && ctrl && key == GLFW_KEY_Q) { window.RequestClose(); return; }
        if (press && ctrl && key == GLFW_KEY_D) { app.ToggleTheme(); return; }
        if (press && ctrl && key == GLFW_KEY_N) { app.OpenNewSessionDialog(); return; }
        if (press && ctrl && key == GLFW_KEY_W) { app.CloseActiveTab(); return; }
        if (press && ctrl && key == GLFW_KEY_E) { app.ExportActive(shift); return; }
        // Escape never quits (a stray press would throw away a draft): it closes menus and dialogs,
        // or stops a streaming reply.
        if (press && key == GLFW_KEY_ESCAPE) { app.Escape(); return; }

        coach::widgets::TextEditSession* box = app.Focus();
        if (!box) return;
        coach::widgets::TextEditSession& in = *box;

        // ---- Clipboard ----
        if (ctrl && key == GLFW_KEY_V) {
            const char* clip = glfwGetClipboardString(window.handle());
            if (clip) in.InsertText(clip);
            return;
        }
        if (press && ctrl && (key == GLFW_KEY_C || key == GLFW_KEY_X)) {
            if (in.HasSelection()) {
                glfwSetClipboardString(window.handle(), in.SelectedText().c_str());
                if (key == GLFW_KEY_X) in.DeleteSelection();
            }
            return;
        }
        if (press && ctrl && key == GLFW_KEY_A) { in.SelectAll(); return; }

        // ---- Editing / navigation ----
        switch (key) {
            case GLFW_KEY_BACKSPACE: in.Backspace(ctrl); break;
            case GLFW_KEY_DELETE: in.Delete(ctrl); break;
            case GLFW_KEY_LEFT: in.MoveLeft(shift, ctrl); break;
            case GLFW_KEY_RIGHT: in.MoveRight(shift, ctrl); break;
            case GLFW_KEY_HOME: in.MoveHome(shift, ctrl); break;
            case GLFW_KEY_END: in.MoveEnd(shift, ctrl); break;
            case GLFW_KEY_UP:
                if (app.RecallLastMessage()) break;
                in.pending_vertical = -1; in.pending_vertical_shift = shift; break;
            case GLFW_KEY_DOWN: in.pending_vertical = 1; in.pending_vertical_shift = shift; break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:
                if (shift && !in.single_line) in.InsertNewline();
                else if (press) app.Submit();
                break;
            default: break;
        }
    };

    double last_time = glfwGetTime();

    auto DrawFrame = [&]() {
        double now = glfwGetTime();
        float dt = static_cast<float>(std::min(0.05, now - last_time));
        last_time = now;

        uint32_t probe_width = 0, probe_height = 0;
        window.GetFramebufferSize(&probe_width, &probe_height);
        if (probe_width == 0 || probe_height == 0) {
            input.clicked = false;
            input.pressed = false;
            pending_wheel_dy = 0.0;
            return;  // minimized - nothing to draw this frame
        }

        const coach::theme::Palette bg = app.theme().Current();
        const float scale = display_scale();
        gpu.RenderFrame(bg.bg.r, bg.bg.g, bg.bg.b, bg.bg.a,
                        [&](WGPURenderPassEncoder pass, uint32_t width, uint32_t height) {
                            ui.BeginFrame(width, height, scale);
                            app.RunFrame(ui, input, pending_wheel_dy, dt);
                            ui.EndFrame(pass);
                        });

        input.clicked = false;
        input.pressed = false;
        pending_wheel_dy = 0.0;
    };

    const int rc = window.Run(DrawFrame);
    app.Shutdown();
    return rc;
}
