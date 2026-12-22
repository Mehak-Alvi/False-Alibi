#include "GameAssets.h"
#include <iostream>
#include <algorithm>

bool GameAssets::LoadOne(Texture2D& texture, const std::string& path, bool required)
{
    if (!FileExists(path.c_str()))
    {
        if (required)
            std::cerr << "[ASSET MISSING] " << path << '\n';

        return !required;
    }

    texture = LoadTexture(path.c_str());

    if (texture.id == 0)
    {
        std::cerr << "[ASSET FAILED] " << path << '\n';
        return !required;
    }

    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);

    std::cout << "[ASSET LOADED] " << path << '\n';

    return true;
}

bool GameAssets::Load(const std::string& root)
{
    bool ok = true;

    auto load = [&](Texture2D& tex, const char* file, bool required)
        {
            const std::string path = root.empty()
                ? file
                : root + "/" + file;

            if (!LoadOne(tex, path, required))
                ok = false;
        };

    load(katrina, "char_katrina.png", true);
    load(victor, "char_victor.png", true);
    load(receptionist, "char_receptionist.png", true);
    load(dockworker, "char_dockworker.png", true);
    load(customs, "char_customs.png", true);

    load(ngoPasskey, "item_ngo_passkey.png", true);
    load(emptySlot, "item_empty_slot.png", true);

    load(evidenceFolder, "ev_folder.png", true);
    load(manifest, "ev_manifest.png", true);
    load(ledger, "ev_ledger.png", true);
    load(photograph, "ev_photograph.png", true);
    load(fingerprint, "ev_fingerprint.png", true);
    load(recording, "ev_recording.png", true);

    load(bureauEmblem, "bureau_emblem.png", true);
    load(stampClassified, "stamp_classified.png", true);
    load(stampArrested, "stamp_arrested.png", true);
    load(stampFailed, "stamp_failed.png", true);

    load(waxSeal, "wax_seal_gold.png", false);

    return ok;
}

void GameAssets::UnloadOne(Texture2D& tex)
{
    if (tex.id != 0)
        UnloadTexture(tex);

    tex = {};
}

void GameAssets::Unload()
{
    UnloadOne(katrina);
    UnloadOne(victor);
    UnloadOne(receptionist);
    UnloadOne(dockworker);
    UnloadOne(customs);

    UnloadOne(ngoPasskey);
    UnloadOne(emptySlot);

    UnloadOne(evidenceFolder);
    UnloadOne(manifest);
    UnloadOne(ledger);
    UnloadOne(photograph);
    UnloadOne(fingerprint);
    UnloadOne(recording);

    UnloadOne(bureauEmblem);
    UnloadOne(stampClassified);
    UnloadOne(stampArrested);
    UnloadOne(stampFailed);
    UnloadOne(waxSeal);
}

void GameAssets::DrawFit(Texture2D tex, Rectangle bounds, Color tint)
{
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0)
        return;

    const float scale = std::min(
        bounds.width / tex.width,
        bounds.height / tex.height
    );

    const float w = tex.width * scale;
    const float h = tex.height * scale;

    Rectangle dst{
        bounds.x + (bounds.width - w) * 0.5f,
        bounds.y + (bounds.height - h) * 0.5f,
        w,
        h
    };

    DrawTexturePro(
        tex,
        { 0, 0, (float)tex.width, (float)tex.height },
        dst,
        { 0, 0 },
        0.0f,
        tint
    );
}

void GameAssets::DrawCover(Texture2D tex, Rectangle bounds, Color tint)
{
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0)
        return;

    const float scale = std::max(
        bounds.width / tex.width,
        bounds.height / tex.height
    );

    const float sw = bounds.width / scale;
    const float sh = bounds.height / scale;

    Rectangle src{
        (tex.width - sw) * 0.5f,
        (tex.height - sh) * 0.5f,
        sw,
        sh
    };

    DrawTexturePro(tex, src, bounds, { 0, 0 }, 0.0f, tint);
}

void GameAssets::DrawStamp(Texture2D tex, Rectangle bounds, float rotation, Color tint)
{
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0)
        return;

    Vector2 origin{
        bounds.width * 0.5f,
        bounds.height * 0.5f
    };

    DrawTexturePro(
        tex,
        { 0, 0, (float)tex.width, (float)tex.height },
        bounds,
        origin,
        rotation,
        tint
    );
}