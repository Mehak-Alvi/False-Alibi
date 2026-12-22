#include <algorithm>
#include <cmath>
#include <string>
#include "raylib.h"
#include "rlgl.h"
#include "Game.h"
#include "UI.h"

namespace {
    std::string findMusicPath() {
        const char* candidates[] = {
            "assets/bg_music.mp3",
            "bg_music.mp3",
            "assets/bg_music.ogg",
            "bg_music.ogg",
            "assets/bg_music.wav",
            "bg_music.wav",
            "assets/audio/bg_music.mp3",
            "assets/audio/bg_music.ogg",
            "assets/audio/bg_music.wav",
            "assets/music/bg_music.mp3",
            "assets/music/bg_music.ogg",
            "assets/music/bg_music.wav",
            "audio/bg_music.mp3",
            "music/bg_music.mp3"
        };
        for (const char* path : candidates) {
            if (FileExists(path) && IsPathFile(path)) {
                return path;
            }
        }
        return "";
    }
}

int main() {
    const int virtualWidth = 1280;
    const int virtualHeight = 720;
    const Color barColor = { 9, 11, 16, 255 };

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1152, 648, "7 Days of Deception");
    SetWindowMinSize(640, 360);
    SetTargetFPS(60);

    // Pick a comfortable initial 16:9 window size that fits any monitor with room for the taskbar/title bar
    const int monitor = GetCurrentMonitor();
    const int monW = GetMonitorWidth(monitor);
    const int monH = GetMonitorHeight(monitor);
    if (monW > 0 && monH > 0) {
        int targetW = std::min(virtualWidth, static_cast<int>(monW * 0.85f));
        int targetH = static_cast<int>(targetW * (static_cast<float>(virtualHeight) / static_cast<float>(virtualWidth)));

        const int maxUsableH = static_cast<int>(monH * 0.82f);
        if (targetH > maxUsableH) {
            targetH = maxUsableH;
            targetW = static_cast<int>(targetH * (static_cast<float>(virtualWidth) / static_cast<float>(virtualHeight)));
        }

        targetW = std::max(640, targetW);
        targetH = std::max(360, targetH);

        const Vector2 monPos = GetMonitorPosition(monitor);
        SetWindowSize(targetW, targetH);
        SetWindowPosition(
            static_cast<int>(monPos.x) + (monW - targetW) / 2,
            static_cast<int>(monPos.y) + (monH - targetH) / 2
        );
    }

    // Fixed 1280x720 virtual canvas so BeginScissorMode inside UI.cpp always clips accurately
    // at any window size, aspect ratio, or borderless fullscreen (F11)
    RenderTexture2D target = LoadRenderTexture(virtualWidth, virtualHeight);
    if (target.id != 0) {
        SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(target.texture, TEXTURE_WRAP_CLAMP);
    }
    else {
        TraceLog(LOG_WARNING, "MAIN: Could not create 1280x720 render texture; falling back to Camera2D.");
    }

    InitAudioDevice();
    Music bgMusic = { 0 };
    bool hasBgMusic = false;
    if (IsAudioDeviceReady()) {
        const std::string musicPath = findMusicPath();
        if (!musicPath.empty()) {
            bgMusic = LoadMusicStream(musicPath.c_str());
            if (bgMusic.stream.buffer != nullptr && bgMusic.ctxData != nullptr) {
                bgMusic.looping = true;
                SetMusicVolume(bgMusic, 0.45f); // 0.0f to 1.0f — adjust to taste
                PlayMusicStream(bgMusic);
                hasBgMusic = true;
            }
            else {
                TraceLog(LOG_WARNING, "MAIN: Failed to load background music stream: %s", musicPath.c_str());
                if (bgMusic.stream.buffer != nullptr || bgMusic.ctxData != nullptr) {
                    UnloadMusicStream(bgMusic);
                }
                bgMusic = { 0 };
            }
        }
    }

    // Scoped block guarantees Game and UI (including gCloudLayers) destruct before OpenGL closes
    {
        Game game;
        UI ui(game);

        while (!WindowShouldClose()) {
            if (IsKeyPressed(KEY_F11)) {
                ToggleBorderlessWindowed();
            }
            if (hasBgMusic) {
                UpdateMusicStream(bgMusic);
            }
            if (IsWindowMinimized()) {
                BeginDrawing();
                ClearBackground(barColor);
                EndDrawing();
                continue;
            }

            const float screenW = static_cast<float>(GetScreenWidth());
            const float screenH = static_cast<float>(GetScreenHeight());

            if (screenW <= 0.0f || screenH <= 0.0f) {
                BeginDrawing();
                ClearBackground(barColor);
                EndDrawing();
                continue;
            }

            const float scale = std::min(
                screenW / static_cast<float>(virtualWidth),
                screenH / static_cast<float>(virtualHeight)
            );
            if (scale <= 0.0f) {
                BeginDrawing();
                ClearBackground(barColor);
                EndDrawing();
                continue;
            }

            const float drawW = static_cast<float>(virtualWidth) * scale;
            const float drawH = static_cast<float>(virtualHeight) * scale;
            const float offsetX = (screenW - drawW) * 0.5f;
            const float offsetY = (screenH - drawH) * 0.5f;

            // Map physical window mouse coordinates to the 1280x720 virtual UI space
            // (Leaving coordinates unclamped prevents false button hovers over the letterbox bars)
            const Vector2 rawMouse = GetMousePosition();
            const Vector2 virtualMouse = {
                (rawMouse.x - offsetX) / scale,
                (rawMouse.y - offsetY) / scale
            };

            if (target.id != 0) {
                // 1. Render UI at exact 1280x720 resolution
                BeginTextureMode(target);
                ClearBackground(barColor);
                ui.updateAndDraw(virtualMouse);
                EndTextureMode();

                // 2. Blit letterboxed to the window (disabling blend prevents translucent UI layers
                //    that lowered the FBO alpha channel from bleeding barColor onto dark panels)
                BeginDrawing();
                ClearBackground(barColor);

                const Rectangle src = {
                    0.0f,
                    0.0f,
                    static_cast<float>(target.texture.width),
                    -static_cast<float>(target.texture.height)
                };
                const Rectangle dst = { offsetX, offsetY, drawW, drawH };

                rlDrawRenderBatchActive();
                rlDisableColorBlend();
                DrawTexturePro(target.texture, src, dst, { 0.0f, 0.0f }, 0.0f, WHITE);
                rlDrawRenderBatchActive();
                rlEnableColorBlend();

                EndDrawing();
            }
            else {
                // Fallback if the GPU cannot allocate the 1280x720 render texture
                Camera2D cam = { 0 };
                cam.offset = { offsetX, offsetY };
                cam.target = { 0.0f, 0.0f };
                cam.rotation = 0.0f;
                cam.zoom = scale;

                BeginDrawing();
                ClearBackground(barColor);
                BeginMode2D(cam);
                ui.updateAndDraw(virtualMouse);
                EndMode2D();

                if (offsetX > 0.0f) {
                    DrawRectangle(0, 0, static_cast<int>(std::ceil(offsetX)), static_cast<int>(screenH), barColor);
                    const int rx = static_cast<int>(std::floor(offsetX + drawW));
                    DrawRectangle(rx, 0, static_cast<int>(std::ceil(screenW)) - rx, static_cast<int>(screenH), barColor);
                }
                if (offsetY > 0.0f) {
                    DrawRectangle(0, 0, static_cast<int>(screenW), static_cast<int>(std::ceil(offsetY)), barColor);
                    const int by = static_cast<int>(std::floor(offsetY + drawH));
                    DrawRectangle(0, by, static_cast<int>(screenW), static_cast<int>(std::ceil(screenH)) - by, barColor);
                }

                EndDrawing();
            }
        }
    }

    if (target.id != 0) {
        UnloadRenderTexture(target);
    }
    if (hasBgMusic) {
        UnloadMusicStream(bgMusic);
    }
    if (IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
    CloseWindow();
    return 0;
}