#pragma once
#include "raylib.h"
#include <string>

// Owns the new character, inventory, evidence and bureau-branding textures.
// Load only after InitWindow(); call Unload before CloseWindow().
class GameAssets {
public:
    Texture2D katrina{}, victor{}, receptionist{}, dockworker{}, customs{};
    Texture2D ngoPasskey{}, emptySlot{};
    Texture2D evidenceFolder{}, manifest{}, ledger{}, photograph{}, fingerprint{}, recording{};
    Texture2D bureauEmblem{}, stampClassified{}, stampArrested{}, stampFailed{}, waxSeal{};

    // Missing files are warnings, not fatal: the existing UI can keep its fallback drawing.
    bool Load(const std::string& assetRoot = "assets");
    void Unload();

    static void DrawFit(Texture2D texture, Rectangle bounds, Color tint = WHITE);
    static void DrawCover(Texture2D texture, Rectangle bounds, Color tint = WHITE);
    static void DrawStamp(Texture2D texture, Rectangle bounds, float rotation = 0.0f,
        Color tint = WHITE);

private:
    bool LoadOne(Texture2D& texture, const std::string& path, bool required);
    static void UnloadOne(Texture2D& texture);
};

