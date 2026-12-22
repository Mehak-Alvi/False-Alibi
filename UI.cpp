#include "UI.h"
#include <sstream>
#include <algorithm>
#include <cmath>
#include <vector>
#include <queue>
#include <cctype>

namespace {
    std::string toLowerStr(std::string s) {
        for (char& c : s) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return s;
    }

    std::string extractFileName(const std::string& path) {
        size_t pos = path.find_last_of("/\\");
        return (pos == std::string::npos) ? path : path.substr(pos + 1);
    }

    // Strips stacked extensions (e.g. "airport.png.jpg" -> "airport")
    std::string stripImageExtensions(std::string fileName) {
        fileName = toLowerStr(fileName);
        const char* exts[] = { ".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif" };
        bool stripped = true;
        while (stripped) {
            stripped = false;
            for (const char* ext : exts) {
                size_t elen = std::char_traits<char>::length(ext);
                if (fileName.size() > elen && fileName.compare(fileName.size() - elen, elen, ext) == 0) {
                    fileName.erase(fileName.size() - elen);
                    stripped = true;
                    break;
                }
            }
        }
        return fileName;
    }

    Font loadFirstAvailableFont(const std::vector<const char*>& paths, int loadSize, bool& outOwns) {
        outOwns = false;
        for (const char* path : paths) {
            if (!FileExists(path)) continue;
            Font f = LoadFontEx(path, loadSize, nullptr, 0);
            if (f.texture.id != 0) {
                SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
                outOwns = true;
                return f;
            }
        }
        return GetFontDefault();
    }

    int fitFontSize(Font font, const std::string& text, int maxFontSize, int minFontSize, float spacing, float maxWidth) {
        if (maxWidth <= 4.0f) return minFontSize;
        int size = maxFontSize;
        while (size > minFontSize && MeasureTextEx(font, text.c_str(), static_cast<float>(size), spacing).x > maxWidth) {
            --size;
        }
        return size;
    }

    unsigned char clampByte(float v) {
        if (v < 0.0f) return 0;
        if (v > 255.0f) return 255;
        return static_cast<unsigned char>(v);
    }

    float colorLuminance(Color c) {
        return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
    }

    int colorChroma(Color c) {
        return std::max({ c.r, c.g, c.b }) - std::min({ c.r, c.g, c.b });
    }
    float clamp01(float v) {
        if (v < 0.0f) return 0.0f;
        if (v > 1.0f) return 1.0f;
        return v;
    }

    float wrap01(float v) {
        float r = std::fmod(v, 1.0f);
        return (r < 0.0f) ? (r + 1.0f) : r;
    }

    float smoothStep(float edge0, float edge1, float x) {
        float t = clamp01((x - edge0) / (edge1 - edge0));
        return t * t * (3.0f - 2.0f * t);
    }

    float easeOutBack(float t) {
        const float c1 = 1.70158f;
        const float c3 = c1 + 1.0f;
        float p = clamp01(t) - 1.0f;
        return 1.0f + c3 * p * p * p + c1 * p * p;
    }

    bool hasEvidenceTitle(const CaseFile& cf, const std::string& title) {
        const auto list = cf.getEvidenceList();
        for (const Evidence& ev : list) {
            if (ev.getTitle() == title) return true;
        }
        return false;
    }

    int countUnanalyzedClues(const CaseFile& cf) {
        int count = 0;
        const auto list = cf.getEvidenceList();
        for (const Evidence& ev : list) {
            if (!ev.getIsAnalyzed()) ++count;
        }
        return count;
    }

    enum class StageMood {
        NEUTRAL,
        POSITIVE,
        DISCOVERY,
        RISK_ALERT,
        BLOCKED,
        STEALTH
    };

    enum class SpeakerSide {
        NONE,
        LEFT,
        RIGHT
    };

    struct FloatingChip {
        std::string text;
        Color color;
        float x;
        float y;
        float life;
        float maxLife;
    };

    struct ExhibitPopup {
        bool active;
        bool isPasskey;
        std::string title;
        std::string badge;
        Color accent;
        float timer;
        float maxTimer;
    };

    struct StageState {
        int lastLocIndex = -1;
        SpeakerSide speaker = SpeakerSide::LEFT;
        std::string speakerName = "VICTOR";
        std::string speechText = "Day 1. Katrina's laundering stolen antiquities through that NGO. Let's crack this wide open before Day 7.";
        float speechReveal = 0.0f;
        std::vector<std::string> outcomeChips;
        std::vector<Color> outcomeColors;
        StageMood mood = StageMood::NEUTRAL;
        float moodTimer = 0.0f;
        float shakeTimer = 0.0f;
        float shakePower = 0.0f;
        float zoomPunch = 0.0f;
        float leftEnter = 0.0f;
        float rightEnter = 0.0f;
        float meterPulse[3] = { 0.0f, 0.0f, 0.0f };
        float choiceHover[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        bool showRawLog = false;
        std::vector<FloatingChip> chips;
        ExhibitPopup popup = { false, false, "", "",{ 255, 255, 255, 255 }, 0.0f, 2.8f };
    };

    StageState gStage;

    void resetStageForGame(const Game& game) {
        gStage = StageState{};
        gStage.lastLocIndex = game.getCurrentLocationIndex();
        gStage.leftEnter = 0.0f;
        gStage.rightEnter = 0.0f;
        gStage.speaker = SpeakerSide::LEFT;
        gStage.speakerName = "VICTOR";
        gStage.speechText = "Day 1. Katrina's running stolen antiquities through that NGO. Let's hit NGO HQ and start gathering leads.";
        gStage.speechReveal = 0.0f;
    }

    void addFloatingChip(const std::string& text, Color color, float x, float y) {
        FloatingChip chip;
        chip.text = text;
        chip.color = color;
        chip.x = x;
        chip.y = y;
        chip.life = 0.0f;
        chip.maxLife = 1.55f;
        gStage.chips.push_back(chip);
    }

    void setStageSpeech(
        SpeakerSide side,
        const std::string& name,
        const std::string& line,
        StageMood mood,
        const std::vector<std::string>& chips,
        const std::vector<Color>& chipColors,
        bool replayLeft = false,
        bool replayRight = false
    ) {
        gStage.speaker = side;
        gStage.speakerName = name;
        gStage.speechText = line;
        gStage.speechReveal = 0.0f;
        gStage.mood = mood;
        gStage.moodTimer = (mood == StageMood::NEUTRAL) ? 0.0f : 0.9f;
        gStage.outcomeChips = chips;
        gStage.outcomeColors = chipColors;
        if (replayLeft) gStage.leftEnter = 0.0f;
        if (replayRight) gStage.rightEnter = 0.0f;
    }

    void drawContinuousFogStrip(Texture2D fogTex, Rectangle dst, float phase01, Color tint) {
        if (fogTex.id == 0 || fogTex.width <= 0 || fogTex.height <= 0) return;
        float texW = static_cast<float>(fogTex.width);
        float texH = static_cast<float>(fogTex.height);
        Rectangle src = { wrap01(phase01) * texW, 0.0f, texW, texH };
        DrawTexturePro(fogTex, src, dst, { 0.0f, 0.0f }, 0.0f, tint);
    }
    Texture2D gCloudLayers[3] = { { 0 },{ 0 },{ 0 } };

    unsigned int cloudHash(int x, int y, unsigned int seed) {
        unsigned int h = static_cast<unsigned int>(x) * 374761393u
            + static_cast<unsigned int>(y) * 668265263u
            + seed * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    float cloudLattice(int x, int y, int periodX, unsigned int seed) {
        int wx = ((x % periodX) + periodX) % periodX;
        return static_cast<float>(cloudHash(wx, y, seed)) / 4294967295.0f;
    }

    float periodicValueNoise(float x, float y, int periodX, unsigned int seed) {
        int x0 = static_cast<int>(std::floor(x));
        int y0 = static_cast<int>(std::floor(y));
        float fx = x - static_cast<float>(x0);
        float fy = y - static_cast<float>(y0);
        fx = fx * fx * (3.0f - 2.0f * fx);
        fy = fy * fy * (3.0f - 2.0f * fy);

        float v00 = cloudLattice(x0, y0, periodX, seed);
        float v10 = cloudLattice(x0 + 1, y0, periodX, seed);
        float v01 = cloudLattice(x0, y0 + 1, periodX, seed);
        float v11 = cloudLattice(x0 + 1, y0 + 1, periodX, seed);

        float top = v00 + (v10 - v00) * fx;
        float bot = v01 + (v11 - v01) * fx;
        return top + (bot - top) * fy;
    }

    // Strictly horizontal, seamless, organic FBM cloud strip (no sin(x + y) diagonal waves)
    Texture2D buildHorizontalCloudLayer(int w, int h, int baseFreqX, int baseFreqY, float lowCut, float highCut, unsigned int seed, unsigned char shadeMin, unsigned char shadeMax) {
        Image img = GenImageColor(w, h, BLANK);
        Color* pixels = LoadImageColors(img);
        if (pixels == nullptr) {
            UnloadImage(img);
            return { 0 };
        }

        for (int y = 0; y < h; ++y) {
            float ny = static_cast<float>(y) / static_cast<float>(h - 1);
            // Smooth top & bottom feathering so every layer floats cleanly with zero hard edges
            float vFade = smoothStep(0.0f, 0.24f, ny) * (1.0f - smoothStep(0.56f, 1.0f, ny));

            for (int x = 0; x < w; ++x) {
                float nx = static_cast<float>(x) / static_cast<float>(w);

                float sum = 0.0f;
                float amp = 0.52f;
                float norm = 0.0f;
                int fx = baseFreqX; // Integer frequencies keep X wrap 100% seamless
                int fy = baseFreqY;

                for (int oct = 0; oct < 4; ++oct) {
                    sum += periodicValueNoise(nx * static_cast<float>(fx), ny * static_cast<float>(fy), fx, seed + static_cast<unsigned int>(oct * 97)) * amp;
                    norm += amp;
                    amp *= 0.5f;
                    fx *= 2;
                    fy *= 2;
                }

                float n = (norm > 0.0f) ? (sum / norm) : 0.0f;
                float billow = smoothStep(lowCut, highCut, n);
                float alpha = clamp01(billow * vFade);

                // Slightly brighter crests on top, cooler steel-grey undersides below
                float lightMix = clamp01(billow * (1.0f - ny * 0.42f));
                float baseShade = static_cast<float>(shadeMin) + lightMix * static_cast<float>(shadeMax - shadeMin);
                pixels[y * w + x] = {
                    clampByte(baseShade),
                    clampByte(baseShade + 7.0f),
                    clampByte(baseShade + 16.0f),
                    clampByte(alpha * 255.0f)
                };
            }
        }

        Image outImg = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        Texture2D tex = LoadTextureFromImage(outImg);
        UnloadImageColors(pixels);
        UnloadImage(img);
        if (tex.id != 0) {
            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
        }
        return tex;
    }

    void ensureProceduralClouds() {
        if (gCloudLayers[0].id != 0) return;
        // Back: broad, flat drifting mist bank
        gCloudLayers[0] = buildHorizontalCloudLayer(768, 128, 4, 2, 0.36f, 0.74f, 101u, 168, 224);
        // Mid: distinct silver-white cloud puffs
        gCloudLayers[1] = buildHorizontalCloudLayer(768, 128, 6, 3, 0.42f, 0.78f, 307u, 186, 242);
        // Front: thinner, faster wispy horizontal layer
        gCloudLayers[2] = buildHorizontalCloudLayer(768, 128, 9, 3, 0.47f, 0.80f, 613u, 206, 250);
    }
    void beginVirtualScissor(Rectangle virtRect) {
        const int sx = static_cast<int>(std::floor(virtRect.x));
        const int sy = static_cast<int>(std::floor(virtRect.y));
        const int sw = static_cast<int>(std::ceil(virtRect.x + virtRect.width)) - sx;
        const int sh = static_cast<int>(std::ceil(virtRect.y + virtRect.height)) - sy;
        BeginScissorMode(sx, sy, std::max(0, sw), std::max(0, sh));
    }
    void drawActorCard(
        Rectangle baseRect,
        Texture2D tex,
        const std::string& label,
        Font labelFont,
        Color rimColor,
        bool isSpeaking,
        bool isTalkingNow,
        bool isLeft,
        float enterT,
        StageMood mood,
        float moodTimer,
        float timeSec
    ) {
        if (tex.id == 0) return;

        float slideEase = easeOutBack(enterT);
        float slideOffset = (1.0f - slideEase) * (isLeft ? -145.0f : 145.0f);
        float idleBob = std::sin(timeSec * 2.1f + (isLeft ? 0.0f : 1.7f)) * 2.5f;
        float talkBounce = (isSpeaking && isTalkingNow) ? (-std::fabs(std::sin(timeSec * 14.5f)) * 4.5f) : 0.0f;

        float moodX = 0.0f;
        float moodTilt = 0.0f;
        if (isSpeaking && moodTimer > 0.0f) {
            float amt = clamp01(moodTimer / 0.9f);
            if (mood == StageMood::RISK_ALERT) {
                moodX = std::sin(timeSec * 52.0f) * 5.0f * amt;
                moodTilt = std::sin(timeSec * 36.0f) * 2.4f * amt;
            }
            else if (mood == StageMood::BLOCKED) {
                moodX = std::sin(timeSec * 26.0f) * 4.0f * amt;
                moodTilt = std::sin(timeSec * 20.0f) * 1.8f * amt;
            }
            else if (mood == StageMood::DISCOVERY || mood == StageMood::POSITIVE) {
                moodX = (isLeft ? 7.0f : -7.0f) * amt;
            }
        }

        float scale = isSpeaking ? 1.05f : 0.94f;
        float w = baseRect.width * scale;
        float h = baseRect.height * scale;
        float cx = baseRect.x + baseRect.width * 0.5f + slideOffset + moodX;
        float bottomY = baseRect.y + baseRect.height + idleBob + talkBounce;
        Rectangle r = { cx - w * 0.5f, bottomY - h, w, h };

        // Ground shadow & active rim halo
        DrawEllipse(static_cast<int>(cx), static_cast<int>(bottomY + 3.0f), w * 0.44f, 6.0f, Color{ 0, 0, 0, 145 });
        if (isSpeaking) {
            unsigned char glowA = clampByte(48.0f + std::sin(timeSec * 4.5f) * 16.0f);
            DrawRectangleRounded({ r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f }, 0.08f, 6, Color{ rimColor.r, rimColor.g, rimColor.b, glowA });
        }

        DrawRectangleRounded({ r.x + 2.0f, r.y + 4.0f, r.width, r.height }, 0.07f, 6, Color{ 0, 0, 0, 155 });
        DrawRectangleRounded(r, 0.07f, 6, Color{ 16, 20, 27, 250 });

        // Top-biased cover crop inside portrait frame so faces stay framed cleanly
        Rectangle photo = { r.x + 4.0f, r.y + 4.0f, r.width - 8.0f, r.height - 26.0f };
        float texW = static_cast<float>(tex.width);
        float texH = static_cast<float>(tex.height);
        float coverScale = std::max(photo.width / texW, photo.height / texH);
        float srcW = photo.width / coverScale;
        float srcH = photo.height / coverScale;
        Rectangle src = { (texW - srcW) * 0.5f, (texH - srcH) * 0.10f, srcW, srcH };
        Color tint = isSpeaking ? WHITE : Color{ 168, 178, 194, 232 };
        DrawTexturePro(tex, src, photo, { 0.0f, 0.0f }, moodTilt * 0.15f, tint);

        // Nameplate strip across bottom of actor card
        DrawRectangleRounded({ r.x + 4.0f, r.y + r.height - 23.0f, r.width - 8.0f, 19.0f }, 0.18f, 4, isSpeaking ? Color{ 20, 25, 34, 245 } : Color{ 14, 17, 22, 220 });
        float fSize = 10.0f;
        float spacing = 0.8f;
        Vector2 tsz = MeasureTextEx(labelFont, label.c_str(), fSize, spacing);
        while (tsz.x > r.width - 14.0f && fSize > 7.0f) {
            fSize -= 0.5f;
            tsz = MeasureTextEx(labelFont, label.c_str(), fSize, spacing);
        }
        DrawTextEx(labelFont, label.c_str(), { cx - tsz.x * 0.5f, r.y + r.height - 19.0f }, fSize, spacing, isSpeaking ? rimColor : Color{ 170, 180, 194, 220 });

        Color borderCol = isSpeaking ? rimColor : Color{ 82, 94, 112, 195 };
        DrawRectangleRoundedLinesEx(r, 0.07f, 6, isSpeaking ? 2.1f : 1.1f, borderCol);
    }

    void drawSpeechBubble(
        Rectangle viewport,
        SpeakerSide side,
        const std::string& speakerName,
        const std::string& visibleText,
        bool finishedTyping,
        Color accentCol,
        const std::vector<std::string>& chips,
        const std::vector<Color>& chipColors,
        Font bodyFont,
        Font labelFont,
        float timeSec
    ) {
        const float padX = 14.0f;
        const float padY = 12.0f;
        Rectangle bubble = { 0 };
        if (side == SpeakerSide::LEFT) {
            bubble = { viewport.x + 150.0f, viewport.y + 84.0f, 434.0f, 134.0f };
        }
        else if (side == SpeakerSide::RIGHT) {
            bubble = { viewport.x + 26.0f, viewport.y + 84.0f, 434.0f, 134.0f };
        }
        else {
            bubble = { viewport.x + 56.0f, viewport.y + 106.0f, viewport.width - 112.0f, 114.0f };
        }

        // Shadow & subtle Episode-style frosted vellum comic bubble
        DrawRectangleRounded({ bubble.x + 3.0f, bubble.y + 5.0f, bubble.width, bubble.height }, 0.14f, 8, Color{ 0, 0, 0, 150 });
        Color fillCol = (side == SpeakerSide::NONE) ? Color{ 18, 23, 31, 236 } : Color{ 242, 245, 250, 246 };
        Color inkCol = (side == SpeakerSide::NONE) ? Color{ 234, 240, 248, 255 } : Color{ 18, 23, 30, 255 };
        DrawRectangleRounded(bubble, 0.14f, 8, fillCol);
        DrawRectangleRoundedLinesEx(bubble, 0.14f, 8, 2.0f, accentCol);

        // Pointer tail aimed toward active character
        if (side == SpeakerSide::LEFT) {
            Vector2 p1 = { bubble.x + 1.0f, bubble.y + 52.0f };
            Vector2 p2 = { bubble.x - 16.0f, bubble.y + 62.0f };
            Vector2 p3 = { bubble.x + 1.0f, bubble.y + 74.0f };
            DrawTriangle(p1, p2, p3, fillCol);
            DrawLineEx(p1, p2, 2.0f, accentCol);
            DrawLineEx(p2, p3, 2.0f, accentCol);
        }
        else if (side == SpeakerSide::RIGHT) {
            Vector2 p1 = { bubble.x + bubble.width - 1.0f, bubble.y + 52.0f };
            Vector2 p2 = { bubble.x + bubble.width + 16.0f, bubble.y + 62.0f };
            Vector2 p3 = { bubble.x + bubble.width - 1.0f, bubble.y + 74.0f };
            DrawTriangle(p1, p3, p2, fillCol);
            DrawLineEx(p1, p2, 2.0f, accentCol);
            DrawLineEx(p2, p3, 2.0f, accentCol);
        }

        // Speaker tab sitting along top edge of bubble
        float tabW = MeasureTextEx(labelFont, speakerName.c_str(), 10.0f, 1.0f).x + 20.0f;
        float tabX = (side == SpeakerSide::RIGHT) ? (bubble.x + bubble.width - tabW - 14.0f) : (bubble.x + 14.0f);
        Rectangle tab = { tabX, bubble.y - 12.0f, tabW, 22.0f };
        DrawRectangleRounded(tab, 0.35f, 6, accentCol);
        DrawRectangleRoundedLinesEx(tab, 0.35f, 6, 1.0f, Color{ 255, 255, 255, 110 });
        DrawTextEx(labelFont, speakerName.c_str(), { tab.x + 10.0f, tab.y + 6.0f }, 10.0f, 1.0f, WHITE);

        // Word-wrap speech text manually (cleanly handles line breaks)
        float maxTextW = bubble.width - padX * 2.0f;
        float cursorY = bubble.y + padY + 6.0f;
        float maxBottomY = bubble.y + bubble.height - (chips.empty() ? 18.0f : 34.0f);
        std::istringstream wordStream(visibleText);
        std::string word;
        std::string line;
        while (wordStream >> word) {
            std::string test = line.empty() ? word : (line + " " + word);
            if (MeasureTextEx(bodyFont, test.c_str(), 15.0f, 0.3f).x <= maxTextW) {
                line = test;
            }
            else {
                if (cursorY + 18.0f <= maxBottomY) {
                    DrawTextEx(bodyFont, line.c_str(), { bubble.x + padX, cursorY }, 15.0f, 0.3f, inkCol);
                    cursorY += 19.0f;
                }
                line = word;
            }
        }
        if (!line.empty() && cursorY + 18.0f <= maxBottomY) {
            DrawTextEx(bodyFont, line.c_str(), { bubble.x + padX, cursorY }, 15.0f, 0.3f, inkCol);
        }

        // Outcome pills pinned at bottom of speech bubble
        float chipX = bubble.x + padX;
        float chipY = bubble.y + bubble.height - 26.0f;
        for (size_t i = 0; i < chips.size(); ++i) {
            Color c = (i < chipColors.size()) ? chipColors[i] : accentCol;
            float cw = MeasureTextEx(labelFont, chips[i].c_str(), 9.0f, 0.6f).x + 14.0f;
            if (chipX + cw > bubble.x + bubble.width - 28.0f) break;
            Color pillBg = (side == SpeakerSide::NONE) ? Color{ c.r, c.g, c.b, 48 } : Color{ c.r, c.g, c.b, 32 };
            Color txtCol = (side == SpeakerSide::NONE) ? WHITE : Color{ clampByte(c.r * 0.55f), clampByte(c.g * 0.55f), clampByte(c.b * 0.55f), 255 };
            DrawRectangleRounded({ chipX, chipY, cw, 18.0f }, 0.45f, 4, pillBg);
            DrawRectangleRoundedLinesEx({ chipX, chipY, cw, 18.0f }, 0.45f, 4, 1.0f, c);
            DrawTextEx(labelFont, chips[i].c_str(), { chipX + 7.0f, chipY + 4.5f }, 9.0f, 0.6f, txtCol);
            chipX += cw + 6.0f;
        }

        // Subtle blinking continue chevron when line finished
        if (finishedTyping) {
            float bob = std::sin(timeSec * 6.0f) * 2.0f;
            float cx = bubble.x + bubble.width - 18.0f;
            float cy = bubble.y + bubble.height - 15.0f + bob;
            DrawTriangle({ cx - 5.0f, cy - 3.0f }, { cx, cy + 3.0f }, { cx + 5.0f, cy - 3.0f }, accentCol);
        }
    }

    bool drawEpisodeChoiceBubble(
        Rectangle bounds,
        int hoverSlot,
        const std::string& indexLabel,
        const std::string& text,
        const std::string& tag,
        Color accentCol,
        Texture2D icon,
        Vector2 mousePos,
        bool enabled,
        bool isContextual,
        bool pulseGlow,
        bool isDone,
        float dt,
        Font bodyFont,
        Font bodyBoldFont,
        Font labelFont,
        bool& outHovered
    ) {
        bool hovered = enabled && CheckCollisionPointRec(mousePos, bounds);
        outHovered = hovered;
        bool clicked = hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

        float target = hovered ? 1.0f : 0.0f;
        gStage.choiceHover[hoverSlot] += (target - gStage.choiceHover[hoverSlot]) * std::min(1.0f, dt * 14.0f);
        float anim = gStage.choiceHover[hoverSlot];
        float timeSec = static_cast<float>(GetTime());

        Rectangle pill = {
            bounds.x + anim * 5.0f,
            bounds.y - anim * 1.5f,
            bounds.width - anim * 5.0f,
            bounds.height
        };

        if (enabled && pulseGlow) {
            unsigned char ga = clampByte(50.0f + std::sin(timeSec * 5.0f) * 32.0f);
            DrawRectangleRounded({ pill.x - 3.0f, pill.y - 3.0f, pill.width + 6.0f, pill.height + 6.0f }, 0.50f, 10, Color{ accentCol.r, accentCol.g, accentCol.b, ga });
        }

        // Drop shadow
        DrawRectangleRounded({ pill.x + 2.0f, pill.y + 3.0f, pill.width, pill.height }, 0.50f, 10, Color{ 0, 0, 0, 120 });

        Color baseFill = !enabled ? Color{ 20, 23, 28, 225 }
            : isContextual ? Color{ clampByte(24.0f + anim * 22.0f), clampByte(30.0f + anim * 24.0f), clampByte(40.0f + anim * 28.0f), 238 }
            : isDone ? Color{ clampByte(22.0f + anim * 14.0f), clampByte(30.0f + anim * 16.0f), clampByte(34.0f + anim * 16.0f), 235 }
        : Color{ clampByte(28.0f + anim * 20.0f), clampByte(34.0f + anim * 22.0f), clampByte(44.0f + anim * 28.0f), 245 };

        Color borderCol = !enabled ? Color{ 50, 56, 68, 210 }
            : hovered ? Color{ 238, 244, 255, 255 }
            : isContextual ? accentCol
            : isDone ? Color{ 76, 132, 112, 190 }
        : Color{ accentCol.r, accentCol.g, accentCol.b, 200 };

        // Tiny left conversation-bubble tail nub pointing up toward the viewport
        if (!isContextual) {
            Vector2 t1 = { pill.x + 14.0f, pill.y + 2.0f };
            Vector2 t2 = { pill.x + 20.0f, pill.y - 4.0f };
            Vector2 t3 = { pill.x + 26.0f, pill.y + 2.0f };
            DrawTriangle(t1, t3, t2, baseFill);
            DrawLineEx(t1, t2, 1.3f, borderCol);
            DrawLineEx(t2, t3, 1.3f, borderCol);
        }

        DrawRectangleRounded(pill, 0.50f, 10, baseFill);
        if (enabled && anim > 0.02f) {
            DrawRectangleRounded({ pill.x + 2.0f, pill.y + 2.0f, pill.width - 4.0f, pill.height * 0.45f }, 0.50f, 8, Color{ 235, 245, 255, clampByte(anim * 22.0f) });
        }
        DrawRectangleRoundedLinesEx(pill, 0.50f, 10, hovered ? 2.0f : 1.3f, borderCol);

        // Left circular index badge
        float badgeCx = pill.x + 21.0f;
        float badgeCy = pill.y + pill.height * 0.5f;
        DrawCircleV({ badgeCx, badgeCy }, 11.5f, enabled ? Color{ accentCol.r, accentCol.g, accentCol.b, hovered ? static_cast<unsigned char>(220) : static_cast<unsigned char>(130) } : Color{ 46, 52, 62, 220 });
        DrawCircleLines(static_cast<int>(badgeCx), static_cast<int>(badgeCy), 11.5f, hovered ? WHITE : Color{ 225, 232, 244, 150 });
        Vector2 idxSz = MeasureTextEx(labelFont, indexLabel.c_str(), 10.0f, 0.3f);
        DrawTextEx(labelFont, indexLabel.c_str(), { badgeCx - idxSz.x * 0.5f, badgeCy - idxSz.y * 0.5f }, 10.0f, 0.3f, WHITE);

        float textX = pill.x + 41.0f;
        if (icon.id != 0) {
            float texW = static_cast<float>(icon.width);
            float texH = static_cast<float>(icon.height);
            float s = std::min(18.0f / texW, 18.0f / texH);
            float dw = texW * s;
            float dh = texH * s;
            DrawTexturePro(icon, { 0, 0, texW, texH }, { textX, badgeCy - dh * 0.5f, dw, dh }, { 0, 0 }, 0.0f, enabled ? (hovered ? WHITE : accentCol) : Color{ 100, 110, 124, 180 });
            textX += 24.0f;
        }

        // Right pill tag
        float tagW = MeasureTextEx(labelFont, tag.c_str(), 9.5f, 0.6f).x + 16.0f;
        float tagX = pill.x + pill.width - tagW - 10.0f;
        DrawRectangleRounded({ tagX, badgeCy - 10.0f, tagW, 20.0f }, 0.50f, 6, Color{ accentCol.r, accentCol.g, accentCol.b, 38 });
        DrawRectangleRoundedLinesEx({ tagX, badgeCy - 10.0f, tagW, 20.0f }, 0.50f, 6, 1.0f, Color{ accentCol.r, accentCol.g, accentCol.b, 195 });
        DrawTextEx(labelFont, tag.c_str(), { tagX + 8.0f, badgeCy - 5.0f }, 9.5f, 0.6f, enabled ? WHITE : Color{ 130, 140, 155, 200 });

        // First-person dialogue choice text
        float maxW = std::max(40.0f, tagX - textX - 10.0f);
        Font tf = hovered ? bodyBoldFont : bodyFont;
        int fSize = fitFontSize(tf, text, 14, 10, 0.35f, maxW);
        DrawTextEx(tf, text.c_str(), { textX, badgeCy - static_cast<float>(fSize) * 0.5f }, static_cast<float>(fSize), 0.35f, enabled ? Color{ 238, 242, 248, 255 } : Color{ 118, 126, 140, 220 });

        return clicked;
    }

    void getEpisodeChoiceData(
        int locationIndex,
        int choice,
        const Player& player,
        const CaseFile& caseFile,
        std::string& outLine,
        std::string& outTag,
        Color& outColor,
        int& outIconIdx,
        bool& outDone
    ) {
        outDone = false;
        if (locationIndex == 0) {
            if (choice == 1) {
                outLine = "Catch some sleep and black coffee";
                outTag = (player.getEnergy() >= 100) ? "ENERGY FULL" : "+40 ENERGY";
                outColor = (player.getEnergy() >= 100) ? Color{ 120, 134, 152, 255 } : Color{ 52, 208, 132, 255 };
                outIconIdx = 0;
            }
            else if (choice == 2) {
                int un = countUnanalyzedClues(caseFile);
                outLine = "Analyze clues pinned on the corkboard";
                if (caseFile.getEvidenceCount() == 0) outTag = "NO CLUES YET";
                else if (un == 0) { outTag = "ALL ANALYZED"; outDone = true; }
                else outTag = std::to_string(un) + " READY | -10 EN";
                outColor = (un > 0) ? Color{ 72, 166, 248, 255 } : Color{ 120, 134, 152, 255 };
                outIconIdx = 1;
            }
            else {
                outLine = "Lay low and cool off the heat";
                outTag = (caseFile.getSuspicion() == 0) ? "CLEAR (0%)" : "-5 SUSPICION";
                outColor = (caseFile.getSuspicion() == 0) ? Color{ 120, 134, 152, 255 } : Color{ 238, 190, 92, 255 };
                outIconIdx = 2;
            }
        }
        else if (locationIndex == 1) {
            if (choice == 1) {
                outDone = hasEvidenceTitle(caseFile, "Falsified NGO Donor Ledger");
                outLine = "Slip into Katrina's office for the ledger";
                outTag = outDone ? "DONE | LEDGER" : "-15 EN | RISK";
                outColor = outDone ? Color{ 52, 208, 132, 255 } : Color{ 226, 68, 80, 255 };
                outIconIdx = 3;
            }
            else if (choice == 2) {
                outDone = hasEvidenceTitle(caseFile, "Late-Night Dock Shipment Schedule");
                outLine = "Charm the receptionist for late-night leads";
                outTag = outDone ? "DONE | TIP" : "SPEAK | -10 EN";
                outColor = outDone ? Color{ 52, 208, 132, 255 } : Color{ 72, 166, 248, 255 };
                outIconIdx = 4;
            }
            else {
                outLine = "Blend in with donors and watch the lobby";
                outTag = "STEALTH | -5 EN";
                outColor = Color{ 52, 208, 132, 255 };
                outIconIdx = 2;
            }
        }
        else if (locationIndex == 2) {
            if (choice == 1) {
                outDone = hasEvidenceTitle(caseFile, "Smuggled Contraband Manifest");
                bool hasKey = player.hasItem("NGO Passkey");
                outLine = "Crack open the Pier 9 warehouse crates";
                outTag = outDone ? "DONE | CRATES" : (hasKey ? "USE KEY | -20 EN" : "PASSKEY REQ");
                outColor = outDone ? Color{ 52, 208, 132, 255 } : (hasKey ? Color{ 238, 190, 92, 255 } : Color{ 226, 68, 80, 255 });
                outIconIdx = 3;
            }
            else if (choice == 2) {
                outDone = hasEvidenceTitle(caseFile, "Airport Cargo Flight Number");
                outLine = "Corner the dockworker for a shipping tip";
                outTag = outDone ? "DONE | FLIGHT #" : "SPEAK | -10 EN";
                outColor = outDone ? Color{ 52, 208, 132, 255 } : Color{ 72, 166, 248, 255 };
                outIconIdx = 4;
            }
            else {
                outLine = "Shadow the smuggling trucks from afar";
                outTag = "STEALTH | -5 EN";
                outColor = Color{ 52, 208, 132, 255 };
                outIconIdx = 2;
            }
        }
        else {
            if (choice == 1) {
                outDone = hasEvidenceTitle(caseFile, "Katrina's Private Hangar Manifest");
                outLine = "Sneak under the wing into the cargo hangar";
                outTag = outDone ? "DONE | MANIFEST" : "-20 EN | RISK";
                outColor = outDone ? Color{ 52, 208, 132, 255 } : Color{ 226, 68, 80, 255 };
                outIconIdx = 3;
            }
            else if (choice == 2) {
                outDone = hasEvidenceTitle(caseFile, "Bribed Customs Clearance Stamp");
                outLine = "Pressure the customs officer to confess";
                outTag = outDone ? "DONE | STAMP" : "SPEAK | -15 EN";
                outColor = outDone ? Color{ 52, 208, 132, 255 } : Color{ 72, 166, 248, 255 };
                outIconIdx = 4;
            }
            else {
                outLine = "Watch the tarmac and log the jet";
                outTag = "STEALTH | -5 EN";
                outColor = Color{ 52, 208, 132, 255 };
                outIconIdx = 2;
            }
        }
    }
}

UI::UI(Game& gameRef)
    : game(gameRef),
    bodyFont({ 0 }),
    bodyBoldFont({ 0 }),
    displayFont({ 0 }),
    displayBoldFont({ 0 }),
    labelFont({ 0 }),
    titleCursiveFont({ 0 }),
    ownsBodyFont(false),
    ownsBodyBoldFont(false),
    ownsDisplayFont(false),
    ownsDisplayBoldFont(false),
    ownsLabelFont(false),
    ownsTitleCursiveFont(false),
    titleCursiveSize(54),
    titleCursiveSpacing(1.0f),
    titleCursiveY(30.0f),
    katrinaThumb({ 0 }),
    locationBgs{ { 0 },{ 0 },{ 0 },{ 0 } },
    locationBanners{ { 0 },{ 0 },{ 0 },{ 0 } },
    archiveBg({ 0 }),
    vignetteTex({ 0 }),
    lockedCaseThumbs{ { 0 },{ 0 } },
    fxFogTex({ 0 }),
    folderGrainTex({ 0 }),
    fxCandleSheet({ 0 }),
    fxSteamSheet({ 0 }),
    fxBeaconSheet({ 0 }),
    fxRadarSheet({ 0 }),
    hudIcons{ { 0 },{ 0 },{ 0 } },
    apIcons{ { 0 },{ 0 } },
    locIcons{ { 0 },{ 0 },{ 0 },{ 0 } },
    lockIcon({ 0 }),
    actIcons{ { 0 },{ 0 },{ 0 },{ 0 },{ 0 } },
    audioIcons{ { 0 },{ 0 } },
    charVictorTex({ 0 }),
    charKatrinaTex({ 0 }),
    charReceptionistTex({ 0 }),
    charDockworkerTex({ 0 }),
    charCustomsTex({ 0 }),
    evLedgerTex({ 0 }),
    evFolderTex({ 0 }),
    evManifestTex({ 0 }),
    evRecordingTex({ 0 }),
    evPhotographTex({ 0 }),
    evFingerprintTex({ 0 }),
    itemPasskeyTex({ 0 }),
    itemEmptySlotTex({ 0 }),
    stampArrestedTex({ 0 }),
    stampClassifiedTex({ 0 }),
    stampFailedTex({ 0 }),
    waxSealTex({ 0 }),
    bureauEmblemTex({ 0 }),
    bgDark({ 10, 12, 16, 255 }),
    panelBg({ 15, 19, 25, 198 }),
    panelHeader({ 12, 15, 20, 224 }),
    panelBorder({ 74, 84, 98, 235 }),
    accentSilver({ 176, 188, 206, 255 }),
    accentSilverBright({ 226, 234, 244, 255 }),
    accentRuby({ 226, 68, 80, 255 }),
    accentRubyDeep({ 122, 30, 44, 255 }),
    accentEmerald({ 52, 208, 132, 255 }),
    accentSapphire({ 72, 166, 248, 255 }),
    accentAmber({ 238, 190, 92, 255 }),
    textLight({ 238, 242, 248, 255 }),
    textMuted({ 154, 164, 178, 255 }),
    locHoverAnim{ 0.0f, 0.0f, 0.0f, 0.0f },
    actionHoverAnim{ 0.0f, 0.0f, 0.0f },
    caseHoverAnim(0.0f),
    hoveredActionIndex(-1),
    displayEnergy(100.0f),
    displayCaseStrength(0.0f),
    displaySuspicion(0.0f),
    screenFadeAlpha(1.0f),
    inputLockTimer(0.0f),
    dayBannerTimer(0.0f),
    dossierScrollY(0.0f),
    lastDaySeen(1),
    lastScreenState(GameState::CASE_SELECT),
    cachedLog(""),
    logRevealChars(0.0f),
    audioMuted(false) {

    // Index project assets once (supports ., assets/, images/, sprites/, and subfolders)
    indexProjectFiles();

    // 1. Sleek Noir Game Body Font
    bodyFont = loadFirstAvailableFont({
        "body_font.ttf",
        "body_font.otf",
        "assets/body_font.ttf",
        "C:/Windows/Fonts/GOTHIC.TTF",
        "C:/Windows/Fonts/corbel.ttf",
        "C:/Windows/Fonts/bahnschrift.ttf",
        "C:/Windows/Fonts/calibri.ttf"
        }, 36, ownsBodyFont);

    bodyBoldFont = loadFirstAvailableFont({
        "body_bold_font.ttf",
        "body_bold_font.otf",
        "assets/body_bold_font.ttf",
        "C:/Windows/Fonts/GOTHICB.TTF",
        "C:/Windows/Fonts/corbelb.ttf",
        "C:/Windows/Fonts/bahnschrift.ttf",
        "C:/Windows/Fonts/calibrib.ttf"
        }, 36, ownsBodyBoldFont);
    if (!ownsBodyBoldFont) bodyBoldFont = bodyFont;

    // 2. High-Contrast Noir Display Fonts (upright bold avoids slanted glyph clipping)
    displayFont = loadFirstAvailableFont({
        "display_font.ttf",
        "display_font.otf",
        "assets/display_font.ttf",
        "C:/Windows/Fonts/BOD_B.TTF",
        "C:/Windows/Fonts/BELLB.TTF",
        "C:/Windows/Fonts/BASKVILL.TTF",
        "C:/Windows/Fonts/GARABD.TTF",
        "C:/Windows/Fonts/palab.ttf"
        }, 64, ownsDisplayFont);
    if (!ownsDisplayFont) displayFont = bodyBoldFont;

    displayBoldFont = loadFirstAvailableFont({
        "display_bold_font.ttf",
        "display_bold_font.otf",
        "display_italic_font.ttf",
        "display_italic_font.otf",
        "assets/display_bold_font.ttf",
        "C:/Windows/Fonts/BOD_B.TTF",
        "C:/Windows/Fonts/COPRGTB.TTF",
        "C:/Windows/Fonts/BELLB.TTF",
        "C:/Windows/Fonts/BASKVILL.TTF",
        "C:/Windows/Fonts/palab.ttf",
        "C:/Windows/Fonts/GOTHICB.TTF"
        }, 64, ownsDisplayBoldFont);
    if (!ownsDisplayBoldFont) displayBoldFont = displayFont;

    // 3. Engraved Badge / Label Font
    labelFont = loadFirstAvailableFont({
        "label_font.ttf",
        "label_font.otf",
        "assets/label_font.ttf",
        "C:/Windows/Fonts/COPRGTB.TTF",
        "C:/Windows/Fonts/bahnschrift.ttf",
        "C:/Windows/Fonts/corbelb.ttf"
        }, 36, ownsLabelFont);
    if (!ownsLabelFont) labelFont = bodyBoldFont;

    // 4. Thin Cursive Hero Title Font ("7 Days of Deception")
    struct FontCandidate {
        const char* path;
        int loadSize;
        int drawSize;
        float spacing;
        float drawY;
    };
    const FontCandidate cursiveCandidates[] = {
        { "title_font.ttf",                 96, 64, 0.4f, 24.0f },
        { "title_font.otf",                 96, 64, 0.4f, 24.0f },
        { "assets/title_font.ttf",          96, 64, 0.4f, 24.0f },
        { "C:/Windows/Fonts/ITCEDSCR.TTF", 108, 76, 0.2f, 16.0f },
        { "C:/Windows/Fonts/KUNSTLER.TTF", 108, 78, 0.2f, 15.0f },
        { "C:/Windows/Fonts/PALSCRI.TTF",  108, 82, 0.2f, 14.0f },
        { "C:/Windows/Fonts/VLADIMIR.TTF",  96, 66, 0.4f, 23.0f },
        { "C:/Windows/Fonts/FREESCPT.TTF",  96, 68, 0.3f, 22.0f },
        { "C:/Windows/Fonts/PRISTINA.TTF",  92, 60, 0.5f, 27.0f },
        { "C:/Windows/Fonts/segoesc.ttf",   88, 52, 0.4f, 32.0f },
        { "C:/Windows/Fonts/palai.ttf",     88, 56, 1.0f, 30.0f }
    };
    for (const auto& c : cursiveCandidates) {
        if (!FileExists(c.path)) continue;
        Font f = LoadFontEx(c.path, c.loadSize, nullptr, 0);
        if (f.texture.id != 0) {
            titleCursiveFont = f;
            SetTextureFilter(titleCursiveFont.texture, TEXTURE_FILTER_BILINEAR);
            titleCursiveSize = c.drawSize;
            titleCursiveSpacing = c.spacing;
            titleCursiveY = c.drawY;
            ownsTitleCursiveFont = true;
            break;
        }
    }
    if (!ownsTitleCursiveFont) {
        titleCursiveFont = displayBoldFont;
    }

    // ---- Rebekah's Character Portraits (loaded first so Katrina can back up Case #01) ----
    charVictorTex = loadOptionalTexture("char_victor");
    charKatrinaTex = loadOptionalTexture("char_katrina");
    charReceptionistTex = loadOptionalTexture("char_receptionist");
    charDockworkerTex = loadOptionalTexture("char_dockworker");
    charCustomsTex = loadOptionalTexture("char_customs");

    // ---- Core Backdrops, Case Photos & Framing (Checklist) ----
    katrinaThumb = loadOptionalTexture("katrina_case", &katrinaFailReason);
    if (katrinaThumb.id == 0 && charKatrinaTex.id != 0) {
        katrinaFailReason.clear(); // falls back cleanly to char_katrina.png at draw time
    }
    locationBgs[0] = loadOptionalTexture("safehouse", &locFailReasons[0]);
    locationBgs[1] = loadOptionalTexture("ngo_hq", &locFailReasons[1]);
    locationBgs[2] = loadOptionalTexture("docks", &locFailReasons[2]);
    locationBgs[3] = loadOptionalTexture("airport", &locFailReasons[3]);

    // Optional uncropped 1028x216 panoramic center-panel strips
    locationBanners[0] = loadOptionalTexture("banner_safehouse");
    locationBanners[1] = loadOptionalTexture("banner_ngo_hq");
    locationBanners[2] = loadOptionalTexture("banner_docks");
    locationBanners[3] = loadOptionalTexture("banner_airport");

    archiveBg = loadOptionalTexture("bg_archive");
    vignetteTex = loadOptionalTexture("overlay_vignette"); // dedicated transparent corner vignette
    lockedCaseThumbs[0] = loadOptionalTexture("case_02_locked", &caseFailReasons[0]);
    lockedCaseThumbs[1] = loadOptionalTexture("case_03_locked", &caseFailReasons[1]);

    // Charcoal folder fiber texture (custom or procedural)
    folderGrainTex = loadOptionalTexture("folder_tex");
    if (folderGrainTex.id == 0) {
        folderGrainTex = generateFolderGrainTexture();
    }

    // Pure procedural horizontal cloud layers (never loads fx_fog.png)
    ensureProceduralClouds();

    // Optional animated FX sprite sheets
    fxCandleSheet = loadOptionalTexture("fx_candle_sheet");
    fxSteamSheet = loadOptionalTexture("fx_steam_sheet");
    fxBeaconSheet = loadOptionalTexture("fx_beacon_sheet");
    fxRadarSheet = loadOptionalTexture("fx_radar_sheet");

    // HUD stat icons (64x64 transparent white)
    hudIcons[0] = loadIconTexture("icon_energy", false);
    hudIcons[1] = loadIconTexture("icon_case", false);
    hudIcons[2] = loadIconTexture("icon_suspicion", false);

    // AP shield icons
    apIcons[0] = loadIconTexture("icon_ap_full", true);
    apIcons[1] = loadIconTexture("icon_ap_empty", true);

    // Navigation & lock icons
    locIcons[0] = loadIconTexture("icon_loc_safehouse", true);
    locIcons[1] = loadIconTexture("icon_loc_ngo", true);
    locIcons[2] = loadIconTexture("icon_loc_docks", true);
    locIcons[3] = loadIconTexture("icon_loc_airport", true);
    lockIcon = loadIconTexture("icon_lock", true);

    // Action card icons
    actIcons[0] = loadIconTexture("icon_act_rest", true);
    actIcons[1] = loadIconTexture("icon_act_analyze", true);
    actIcons[2] = loadIconTexture("icon_act_stealth", true);
    actIcons[3] = loadIconTexture("icon_act_infiltrate", true);
    actIcons[4] = loadIconTexture("icon_act_question", true);

    // Audio toggle icons
    audioIcons[0] = loadIconTexture("icon_audio_on", true);
    audioIcons[1] = loadIconTexture("icon_audio_off", true);

    // ---- Rebekah's Evidence Thumbnails ----
    evLedgerTex = loadAlphaAsset("ev_ledger");
    evFolderTex = loadAlphaAsset("ev_folder");
    evManifestTex = loadAlphaAsset("ev_manifest");
    evRecordingTex = loadAlphaAsset("ev_recording");
    evPhotographTex = loadAlphaAsset("ev_photograph");
    evFingerprintTex = loadAlphaAsset("ev_fingerprint");

    // ---- Rebekah's Inventory, Branding & Stamp Assets ----
    itemPasskeyTex = loadAlphaAsset("item_ngo_passkey");
    itemEmptySlotTex = loadOptionalTexture("item_empty_slot");
    stampArrestedTex = loadAlphaAsset("stamp_arrested");
    stampClassifiedTex = loadAlphaAsset("stamp_classified");
    stampFailedTex = loadAlphaAsset("stamp_failed");
    waxSealTex = loadAlphaAsset("wax_seal_gold");
    bureauEmblemTex = loadAlphaAsset("bureau_emblem");
}

void UI::unloadTex(Texture2D& tex) {
    if (tex.id != 0) {
        UnloadTexture(tex);
        tex = { 0 };
    }
}

UI::~UI() {
    unloadTex(bureauEmblemTex);
    unloadTex(waxSealTex);
    unloadTex(stampFailedTex);
    unloadTex(stampClassifiedTex);
    unloadTex(stampArrestedTex);
    unloadTex(itemEmptySlotTex);
    unloadTex(itemPasskeyTex);

    unloadTex(evFingerprintTex);
    unloadTex(evPhotographTex);
    unloadTex(evRecordingTex);
    unloadTex(evManifestTex);
    unloadTex(evFolderTex);
    unloadTex(evLedgerTex);

    unloadTex(charCustomsTex);
    unloadTex(charDockworkerTex);
    unloadTex(charReceptionistTex);
    unloadTex(charKatrinaTex);
    unloadTex(charVictorTex);

    for (int i = 0; i < 2; ++i) unloadTex(audioIcons[i]);
    for (int i = 0; i < 5; ++i) unloadTex(actIcons[i]);
    unloadTex(lockIcon);
    for (int i = 0; i < 4; ++i) unloadTex(locIcons[i]);
    for (int i = 0; i < 2; ++i) unloadTex(apIcons[i]);
    for (int i = 0; i < 3; ++i) unloadTex(hudIcons[i]);

    unloadTex(fxRadarSheet);
    unloadTex(fxBeaconSheet);
    unloadTex(fxSteamSheet);
    unloadTex(fxCandleSheet);

    unloadTex(folderGrainTex);
    for (int i = 0; i < 3; ++i) {
        unloadTex(gCloudLayers[i]);
    }
    for (int i = 0; i < 2; ++i) unloadTex(lockedCaseThumbs[i]);
    unloadTex(vignetteTex);
    unloadTex(archiveBg);
    for (int i = 0; i < 4; ++i) {
        unloadTex(locationBanners[i]);
        unloadTex(locationBgs[i]);
    }
    unloadTex(katrinaThumb);

    if (ownsTitleCursiveFont) UnloadFont(titleCursiveFont);
    if (ownsLabelFont) UnloadFont(labelFont);
    if (ownsDisplayBoldFont) UnloadFont(displayBoldFont);
    if (ownsDisplayFont) UnloadFont(displayFont);
    if (ownsBodyBoldFont) UnloadFont(bodyBoldFont);
    if (ownsBodyFont) UnloadFont(bodyFont);
}

void UI::indexProjectFiles() {
    projectFiles.clear();

    // Non-recursive scan of "." avoids indexing build folders like x64/Debug
    if (DirectoryExists(".")) {
        FilePathList rootList = LoadDirectoryFiles(".");
        for (unsigned int i = 0; i < rootList.count; ++i) {
            if (rootList.paths[i] != nullptr && IsPathFile(rootList.paths[i])) {
                projectFiles.emplace_back(rootList.paths[i]);
            }
        }
        UnloadDirectoryFiles(rootList);
    }

    // Recursive scan of asset directories (handles assets/chars/, assets/evidence/, etc.)
    const char* assetDirs[] = { "assets", "images", "sprites" };
    for (const char* dir : assetDirs) {
        if (!DirectoryExists(dir)) continue;
        FilePathList list = LoadDirectoryFilesEx(dir, nullptr, true);
        for (unsigned int i = 0; i < list.count; ++i) {
            if (list.paths[i] != nullptr && IsPathFile(list.paths[i])) {
                projectFiles.emplace_back(list.paths[i]);
            }
        }
        UnloadDirectoryFiles(list);
    }
}

std::string UI::findTexturePath(const std::string& baseName) const {
    std::string target = toLowerStr(baseName);

    // 1. Direct fast-path checks across common folders
    const std::string exactCandidates[] = {
        baseName + ".png",
        baseName + ".jpg",
        baseName + ".jpeg",
        "assets/" + baseName + ".png",
        "images/" + baseName + ".png",
        "sprites/" + baseName + ".png"
    };
    for (const auto& path : exactCandidates) {
        if (FileExists(path.c_str()) && IsPathFile(path.c_str())) {
            return path;
        }
    }

    // 2. Fallback: case-insensitive stem match ignoring stacked extensions
    for (const auto& fullPath : projectFiles) {
        std::string stem = stripImageExtensions(extractFileName(fullPath));
        if (stem == target) {
            return fullPath;
        }
    }

    // 3. Common filename typo fallback for docks -> docs
    if (target == "docks") {
        for (const auto& fullPath : projectFiles) {
            std::string stem = stripImageExtensions(extractFileName(fullPath));
            if (stem == "docs") {
                return fullPath;
            }
        }
    }

    return "";
}

std::string UI::detectFormatName(const unsigned char* data, int dataSize) const {
    if (data == nullptr || dataSize < 4) return "UNKNOWN";
    if (dataSize >= 8 && data[0] == 0x89 && data[1] == 0x50 && data[2] == 0x4E && data[3] == 0x47) return "PNG";
    if (data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) return "JPG";
    if (dataSize >= 12 && data[0] == 'R' && data[1] == 'I' && data[2] == 'F' && data[3] == 'F' &&
        data[8] == 'W' && data[9] == 'E' && data[10] == 'B' && data[11] == 'P') return "WEBP";
    if (dataSize >= 12 && data[4] == 'f' && data[5] == 't' && data[6] == 'y' && data[7] == 'p') return "AVIF/HEIC";
    if (data[0] == 0x42 && data[1] == 0x4D) return "BMP";
    if (data[0] == 'G' && data[1] == 'I' && data[2] == 'F') return "GIF";
    return "UNKNOWN";
}

Image UI::loadImageSmart(const std::string& baseName, std::string* outReason) const {
    Image img = { 0 };
    std::string path = findTexturePath(baseName);
    if (path.empty()) {
        if (outReason) *outReason = baseName + ".png\nNot found";
        return img;
    }

    int dataSize = 0;
    unsigned char* data = LoadFileData(path.c_str(), &dataSize);
    if (data == nullptr || dataSize <= 0) {
        if (data != nullptr) UnloadFileData(data);
        if (outReason) *outReason = extractFileName(path) + "\nUnreadable";
        return LoadImage(path.c_str());
    }

    std::string fmt = detectFormatName(data, dataSize);
    const char* ext = nullptr;
    if (fmt == "PNG") ext = ".png";
    else if (fmt == "JPG") ext = ".jpg";
    else if (fmt == "BMP") ext = ".bmp";
    else if (fmt == "GIF") ext = ".gif";
    else ext = GetFileExtension(path.c_str());

    if (ext != nullptr && ext[0] != '\0' && (fmt == "PNG" || fmt == "JPG" || fmt == "BMP" || fmt == "GIF")) {
        img = LoadImageFromMemory(ext, data, dataSize);
    }
    UnloadFileData(data);

    if (img.data == nullptr) {
        if (fmt == "JPG") {
            if (outReason) *outReason = extractFileName(path) + "\nFake PNG (JPG bytes)\nRe-save as PNG";
        }
        else if (fmt == "WEBP" || fmt == "AVIF/HEIC") {
            if (outReason) *outReason = extractFileName(path) + "\n" + fmt + " file\nRe-save as PNG";
        }
        else {
            if (outReason) *outReason = extractFileName(path) + "\n" + fmt + " decode fail";
        }
        TraceLog(LOG_WARNING, "UI: Could not decode '%s' (detected real format: %s).", path.c_str(), fmt.c_str());
    }
    return img;
}

Texture2D UI::loadOptionalTexture(const std::string& baseName, std::string* outReason) const {
    Texture2D tex = { 0 };
    Image img = loadImageSmart(baseName, outReason);
    if (img.data == nullptr || img.width <= 0 || img.height <= 0) {
        return tex;
    }

    tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id != 0) {
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    }
    return tex;
}

// Preserves original colors and existing transparency; if opaque with a pure white border,
// flood-fills only the connected outer white background without harming dark artwork.
Texture2D UI::loadAlphaAsset(const std::string& baseName) const {
    Texture2D tex = { 0 };
    Image img = loadImageSmart(baseName);
    if (img.data == nullptr || img.width <= 0 || img.height <= 0) {
        return tex;
    }

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color* pixels = LoadImageColors(img);
    if (pixels == nullptr) {
        UnloadImage(img);
        return tex;
    }

    const int w = img.width;
    const int h = img.height;
    const int total = w * h;

    int transparentCount = 0;
    for (int i = 0; i < total; ++i) {
        if (pixels[i].a < 245) ++transparentCount;
    }
    const bool hasTransparency = (transparentCount > std::max(4, total / 100));

    if (!hasTransparency) {
        const Color corners[4] = {
            pixels[0], pixels[w - 1], pixels[(h - 1) * w], pixels[total - 1]
        };
        bool allCornersWhite = true;
        for (int c = 0; c < 4; ++c) {
            if (colorLuminance(corners[c]) < 228.0f || colorChroma(corners[c]) > 22) {
                allCornersWhite = false;
                break;
            }
        }

        if (allCornersWhite) {
            std::vector<unsigned char> removed(total, 0);
            std::queue<int> q;

            auto isBgWhite = [](Color c) -> bool {
                return (colorLuminance(c) > 222.0f && colorChroma(c) < 24);
                };
            auto trySeed = [&](int x, int y) {
                int idx = y * w + x;
                if (!removed[idx] && isBgWhite(pixels[idx])) {
                    removed[idx] = 1;
                    q.push(idx);
                }
                };

            for (int x = 0; x < w; ++x) {
                trySeed(x, 0);
                trySeed(x, h - 1);
            }
            for (int y = 0; y < h; ++y) {
                trySeed(0, y);
                trySeed(w - 1, y);
            }

            const int dx[4] = { 1, -1, 0, 0 };
            const int dy[4] = { 0, 0, 1, -1 };
            while (!q.empty()) {
                int idx = q.front();
                q.pop();
                int cx = idx % w;
                int cy = idx / w;
                pixels[idx].a = 0;
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + dx[k];
                    int ny = cy + dy[k];
                    if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                        int nidx = ny * w + nx;
                        if (!removed[nidx] && isBgWhite(pixels[nidx])) {
                            removed[nidx] = 1;
                            q.push(nidx);
                        }
                    }
                }
            }

            // Soften 1px fringe touching removed white background
            for (int y = 1; y < h - 1; ++y) {
                for (int x = 1; x < w - 1; ++x) {
                    int idx = y * w + x;
                    if (removed[idx]) continue;
                    bool touchesBg = removed[idx - 1] || removed[idx + 1] || removed[idx - w] || removed[idx + w];
                    if (touchesBg && colorLuminance(pixels[idx]) > 185.0f && colorChroma(pixels[idx]) < 32) {
                        float t = (232.0f - colorLuminance(pixels[idx])) / 47.0f;
                        t = std::max(0.0f, std::min(1.0f, t));
                        pixels[idx].a = clampByte(t * 255.0f);
                    }
                }
            }
        }
    }

    Image outImg = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    tex = LoadTextureFromImage(outImg);
    UnloadImageColors(pixels);
    UnloadImage(img);
    if (tex.id != 0) {
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    }
    return tex;
}

Texture2D UI::loadIconTexture(const std::string& baseName, bool forceMonochromeWhite) const {
    Texture2D tex = { 0 };
    Image img = loadImageSmart(baseName);
    if (img.data == nullptr || img.width <= 0 || img.height <= 0) {
        return tex;
    }

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color* pixels = LoadImageColors(img);
    if (pixels == nullptr) {
        UnloadImage(img);
        return tex;
    }

    const int w = img.width;
    const int h = img.height;
    const int total = w * h;

    int transparentCount = 0;
    for (int i = 0; i < total; ++i) {
        if (pixels[i].a < 245) ++transparentCount;
    }
    const bool hasTransparency = (transparentCount > std::max(4, total / 100));

    if (hasTransparency) {
        if (forceMonochromeWhite) {
            double lumSum = 0.0;
            double alphaSum = 0.0;
            for (int i = 0; i < total; ++i) {
                if (pixels[i].a > 24) {
                    lumSum += colorLuminance(pixels[i]) * pixels[i].a;
                    alphaSum += pixels[i].a;
                }
            }
            const float avgFgLum = (alphaSum > 0.0) ? static_cast<float>(lumSum / alphaSum) : 255.0f;

            if (avgFgLum < 130.0f) {
                for (int i = 0; i < total; ++i) {
                    float origA = pixels[i].a / 255.0f;
                    float t = (232.0f - colorLuminance(pixels[i])) / (232.0f - 55.0f);
                    t = std::max(0.0f, std::min(1.0f, t));
                    pixels[i] = { 255, 255, 255, clampByte(t * origA * 255.0f) };
                }
            }
            else {
                for (int i = 0; i < total; ++i) {
                    pixels[i].r = 255;
                    pixels[i].g = 255;
                    pixels[i].b = 255;
                }
            }
        }
    }
    else {
        const Color corners[4] = {
            pixels[0], pixels[w - 1], pixels[(h - 1) * w], pixels[total - 1]
        };
        float cornerLum = 0.0f;
        for (int c = 0; c < 4; ++c) cornerLum += colorLuminance(corners[c]);
        cornerLum *= 0.25f;

        if (cornerLum < 45.0f) {
            for (int i = 0; i < total; ++i) {
                float t = (colorLuminance(pixels[i]) - 22.0f) / (205.0f - 22.0f);
                t = std::max(0.0f, std::min(1.0f, t));
                if (forceMonochromeWhite) {
                    pixels[i] = { 255, 255, 255, clampByte(t * 255.0f) };
                }
                else {
                    pixels[i].a = clampByte(t * 255.0f);
                }
            }
        }
        else if (cornerLum > 210.0f) {
            double chromaSum = 0.0;
            int fgCount = 0;
            for (int i = 0; i < total; ++i) {
                if (colorLuminance(pixels[i]) < 210.0f) {
                    chromaSum += colorChroma(pixels[i]);
                    ++fgCount;
                }
            }
            const float avgChroma = (fgCount > 0) ? static_cast<float>(chromaSum / fgCount) : 0.0f;

            if (forceMonochromeWhite || avgChroma < 28.0f) {
                for (int i = 0; i < total; ++i) {
                    float t = (232.0f - colorLuminance(pixels[i])) / (232.0f - 55.0f);
                    t = std::max(0.0f, std::min(1.0f, t));
                    pixels[i] = { 255, 255, 255, clampByte(t * 255.0f) };
                }
            }
            else {
                std::vector<unsigned char> removed(total, 0);
                std::queue<int> q;
                auto isBgWhite = [](Color c) -> bool {
                    return (colorLuminance(c) > 218.0f && colorChroma(c) < 28);
                    };
                auto trySeed = [&](int x, int y) {
                    int idx = y * w + x;
                    if (!removed[idx] && isBgWhite(pixels[idx])) {
                        removed[idx] = 1;
                        q.push(idx);
                    }
                    };
                for (int x = 0; x < w; ++x) {
                    trySeed(x, 0);
                    trySeed(x, h - 1);
                }
                for (int y = 0; y < h; ++y) {
                    trySeed(0, y);
                    trySeed(w - 1, y);
                }
                const int dx[4] = { 1, -1, 0, 0 };
                const int dy[4] = { 0, 0, 1, -1 };
                while (!q.empty()) {
                    int idx = q.front();
                    q.pop();
                    int cx = idx % w;
                    int cy = idx / w;
                    pixels[idx].a = 0;
                    for (int k = 0; k < 4; ++k) {
                        int nx = cx + dx[k];
                        int ny = cy + dy[k];
                        if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                            int nidx = ny * w + nx;
                            if (!removed[nidx] && isBgWhite(pixels[nidx])) {
                                removed[nidx] = 1;
                                q.push(nidx);
                            }
                        }
                    }
                }
            }
        }
    }

    Image outImg = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    tex = LoadTextureFromImage(outImg);
    UnloadImageColors(pixels);
    UnloadImage(img);
    if (tex.id != 0) {
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    }
    return tex;
}


Texture2D UI::generateFolderGrainTexture() const {
    const int w = 256;
    const int h = 256;
    Image img = GenImageColor(w, h, BLANK);
    Color* pixels = LoadImageColors(img);
    if (pixels == nullptr) {
        UnloadImage(img);
        return { 0 };
    }

    unsigned int seed = 0x5A17C9E1u;
    auto nextRand = [&seed]() -> unsigned int {
        seed = seed * 1664525u + 1013904223u;
        return seed;
        };

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int idx = y * w + x;
            bool light = ((nextRand() % 256) > 128);
            unsigned char a = static_cast<unsigned char>(nextRand() % 18);
            pixels[idx] = light ? Color{ 208, 218, 232, a } : Color{ 8, 10, 14, a };
        }
    }

    for (int s = 0; s < 38; ++s) {
        int sx = static_cast<int>(nextRand() % w);
        int sy = static_cast<int>(nextRand() % h);
        int len = 12 + static_cast<int>(nextRand() % 44);
        int dx = (nextRand() % 2 == 0) ? 1 : -1;
        unsigned char a = static_cast<unsigned char>(10 + (nextRand() % 16));
        for (int k = 0; k < len; ++k) {
            int px = (sx + dx * k + w) % w;
            int py = (sy + (k / 3)) % h;
            pixels[py * w + px] = { 196, 206, 222, a };
        }
    }

    Image outImg = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    Texture2D tex = LoadTextureFromImage(outImg);
    UnloadImageColors(pixels);
    UnloadImage(img);
    if (tex.id != 0) {
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    }
    return tex;
}

void UI::drawTextureCover(Texture2D tex, Rectangle bounds, Color tint) const {
    drawTextureCoverTop(tex, bounds, 0.5f, tint);
}

void UI::drawTextureCoverTop(Texture2D tex, Rectangle bounds, float yBias, Color tint) const {
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0 || bounds.width <= 0 || bounds.height <= 0) return;
    float texW = static_cast<float>(tex.width);
    float texH = static_cast<float>(tex.height);
    float scale = std::max(bounds.width / texW, bounds.height / texH);
    float srcW = bounds.width / scale;
    float srcH = bounds.height / scale;
    float clampedBias = std::max(0.0f, std::min(1.0f, yBias));
    Rectangle src = { (texW - srcW) * 0.5f, (texH - srcH) * clampedBias, srcW, srcH };
    DrawTexturePro(tex, src, bounds, { 0.0f, 0.0f }, 0.0f, tint);
}

void UI::drawTextureFit(Texture2D tex, Rectangle bounds, Color tint) const {
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0 || bounds.width <= 0 || bounds.height <= 0) return;
    float texW = static_cast<float>(tex.width);
    float texH = static_cast<float>(tex.height);
    float scale = std::min(bounds.width / texW, bounds.height / texH);
    float drawW = texW * scale;
    float drawH = texH * scale;
    Rectangle src = { 0.0f, 0.0f, texW, texH };
    Rectangle dst = {
        bounds.x + (bounds.width - drawW) * 0.5f,
        bounds.y + (bounds.height - drawH) * 0.5f,
        drawW,
        drawH
    };
    DrawTexturePro(tex, src, dst, { 0.0f, 0.0f }, 0.0f, tint);
}

void UI::drawSpriteFrame(Texture2D sheet, int defaultFrames, float fps, Rectangle dst, Color tint) const {
    if (sheet.id == 0 || sheet.width <= 0 || sheet.height <= 0) return;
    int frames = defaultFrames;
    if (sheet.width >= sheet.height && sheet.width % sheet.height == 0) {
        frames = sheet.width / sheet.height;
    }
    if (frames < 1) frames = 1;
    int frameIdx = static_cast<int>(std::fmod(GetTime() * fps, static_cast<double>(frames)));
    if (frameIdx < 0) frameIdx = 0;
    float frameW = static_cast<float>(sheet.width) / static_cast<float>(frames);
    Rectangle src = { frameIdx * frameW, 0.0f, frameW, static_cast<float>(sheet.height) };
    DrawTexturePro(sheet, src, dst, { 0.0f, 0.0f }, 0.0f, tint);
}

void UI::drawTextFont(Font font, const std::string& text, float x, float y, int fontSize, float spacing, Color color) const {
    DrawTextEx(font, text.c_str(), { x, y }, static_cast<float>(fontSize), spacing, color);
}

void UI::drawText(const std::string& text, float x, float y, int fontSize, Color color, bool bold) const {
    Font f = bold ? bodyBoldFont : bodyFont;
    DrawTextEx(f, text.c_str(), { x, y }, static_cast<float>(fontSize), 0.6f, color);
}

float UI::measureTextFont(Font font, const std::string& text, int fontSize, float spacing) const {
    return MeasureTextEx(font, text.c_str(), static_cast<float>(fontSize), spacing).x;
}

float UI::measureText(const std::string& text, int fontSize, bool bold) const {
    Font f = bold ? bodyBoldFont : bodyFont;
    return MeasureTextEx(f, text.c_str(), static_cast<float>(fontSize), 0.6f).x;
}

void UI::drawRotatedRectLines(Vector2 center, float w, float h, float rotDeg, float thick, Color color) const {
    float rad = rotDeg * 0.01745329f;
    float c = std::cos(rad);
    float s = std::sin(rad);
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    auto rotPt = [&](float lx, float ly) -> Vector2 {
        return { center.x + lx * c - ly * s, center.y + lx * s + ly * c };
        };
    Vector2 p0 = rotPt(-hw, -hh);
    Vector2 p1 = rotPt(hw, -hh);
    Vector2 p2 = rotPt(hw, hh);
    Vector2 p3 = rotPt(-hw, hh);
    DrawLineEx(p0, p1, thick, color);
    DrawLineEx(p1, p2, thick, color);
    DrawLineEx(p2, p3, thick, color);
    DrawLineEx(p3, p0, thick, color);
}

void UI::drawDoubleFrame(Rectangle bounds, float inset, Color outerCol, Color innerCol) const {
    DrawRectangleLinesEx(bounds, 1.3f, outerCol);
    Rectangle inner = { bounds.x + inset, bounds.y + inset, bounds.width - inset * 2.0f, bounds.height - inset * 2.0f };
    DrawRectangleLinesEx(inner, 0.9f, innerCol);

    float s = inset + 1.0f;
    DrawRectangleLinesEx({ bounds.x, bounds.y, s, s }, 1.1f, outerCol);
    DrawRectangleLinesEx({ bounds.x + bounds.width - s, bounds.y, s, s }, 1.1f, outerCol);
    DrawRectangleLinesEx({ bounds.x, bounds.y + bounds.height - s, s, s }, 1.1f, outerCol);
    DrawRectangleLinesEx({ bounds.x + bounds.width - s, bounds.y + bounds.height - s, s, s }, 1.1f, outerCol);
}

void UI::drawGlassPanel(Rectangle bounds, Color borderColor, bool highlightTop) const {
    DrawRectangleRounded({ bounds.x + 4.0f, bounds.y + 7.0f, bounds.width, bounds.height }, 0.025f, 6, Color{ 0, 0, 0, 145 });
    DrawRectangleRounded(bounds, 0.025f, 6, panelBg);

    if (highlightTop) {
        DrawRectangleGradientV(
            static_cast<int>(bounds.x + 2),
            static_cast<int>(bounds.y + 2),
            static_cast<int>(bounds.width - 4),
            48,
            Color{ 210, 224, 245, 18 },
            Color{ 210, 224, 245, 0 }
        );
    }
    DrawRectangleRoundedLinesEx(bounds, 0.025f, 6, 1.3f, borderColor);
}

void UI::drawBadge(float x, float y, const std::string& text, Color bgCol, Color borderCol, Color txtCol, Texture2D icon) const {
    int fontSize = 11;
    float iconOffset = (icon.id != 0) ? 16.0f : 0.0f;
    float w = measureTextFont(labelFont, text, fontSize, 0.9f) + 18.0f + iconOffset;
    float h = 22.0f;
    DrawRectangleRounded({ x, y, w, h }, 0.14f, 4, bgCol);
    DrawRectangleRoundedLinesEx({ x, y, w, h }, 0.14f, 4, 1.0f, borderCol);
    if (icon.id != 0) {
        drawTextureFit(icon, { x + 6.0f, y + 4.5f, 13.0f, 13.0f }, txtCol);
    }
    drawTextFont(labelFont, text, x + 9.0f + iconOffset, y + 5.0f, fontSize, 0.9f, txtCol);
}

// --- PHYSICAL DOSSIER COMPONENTS (ARCHIVE SCREEN) ---

void UI::drawTapeStrip(Vector2 center, float w, float h, float rotDeg) const {
    DrawRectanglePro({ center.x + 1.0f, center.y + 2.0f, w, h }, { w * 0.5f, h * 0.5f }, rotDeg, Color{ 0, 0, 0, 62 });
    DrawRectanglePro({ center.x, center.y, w, h }, { w * 0.5f, h * 0.5f }, rotDeg, Color{ 198, 206, 218, 128 });
    drawRotatedRectLines(center, w, h, rotDeg, 0.8f, Color{ 242, 246, 252, 72 });
}

void UI::drawSilverPin(Vector2 pos) const {
    DrawCircleV({ pos.x + 1.5f, pos.y + 2.0f }, 4.5f, Color{ 0, 0, 0, 155 });
    DrawCircleV(pos, 4.4f, Color{ 44, 50, 60, 255 });
    DrawCircleV(pos, 3.4f, Color{ 176, 188, 204, 255 });
    DrawCircleV({ pos.x - 1.1f, pos.y - 1.1f }, 1.2f, Color{ 245, 248, 255, 245 });
}

void UI::drawRubberStamp(Vector2 center, float w, float h, float rotDeg, const std::string& text, Color inkColor) const {
    DrawRectanglePro({ center.x, center.y, w, h }, { w * 0.5f, h * 0.5f }, rotDeg, Color{ inkColor.r, inkColor.g, inkColor.b, 26 });
    drawRotatedRectLines(center, w, h, rotDeg, 2.3f, inkColor);
    drawRotatedRectLines(center, w - 7.0f, h - 7.0f, rotDeg, 1.0f, Color{ inkColor.r, inkColor.g, inkColor.b, clampByte(inkColor.a * 0.84f) });

    float fontSize = 16.0f;
    float spacing = 1.8f;
    Vector2 sz = MeasureTextEx(labelFont, text.c_str(), fontSize, spacing);
    while (sz.x > w - 16.0f && fontSize > 10.0f) {
        fontSize -= 1.0f;
        sz = MeasureTextEx(labelFont, text.c_str(), fontSize, spacing);
    }
    DrawTextPro(labelFont, text.c_str(), center, { sz.x * 0.5f, sz.y * 0.5f }, rotDeg, fontSize, spacing, inkColor);
}

void UI::drawStampImageOrFallback(Texture2D stampTex, Vector2 center, float w, float h, float rotDeg, const std::string& fallbackText, Color inkColor, Color tint) const {
    if (stampTex.id != 0) {
        float texW = static_cast<float>(stampTex.width);
        float texH = static_cast<float>(stampTex.height);
        float scale = std::min(w / texW, h / texH);
        float dw = texW * scale;
        float dh = texH * scale;
        DrawTexturePro(
            stampTex,
            { 0.0f, 0.0f, texW, texH },
            { center.x, center.y, dw, dh },
            { dw * 0.5f, dh * 0.5f },
            rotDeg,
            tint
        );
    }
    else {
        drawRubberStamp(center, w, h, rotDeg, fallbackText, inkColor);
    }
}

void UI::drawDossierCard(
    Rectangle cardBounds,
    int caseIndex,
    bool isActive,
    float hoverAmt,
    Texture2D photoTex,
    const std::string& failReason,
    const std::string& sideTabLabel,
    const std::string& title,
    const std::string& priorityLabel,
    const std::string& aliasText,
    const std::string& metaText,
    const std::string& previewText,
    const std::string& stampText,
    Vector2 mousePos,
    bool& outActionClicked
) {
    outActionClicked = false;
    float liftY = cardBounds.y - (isActive ? hoverAmt * 6.0f : 0.0f);
    float x = cardBounds.x;
    float w = cardBounds.width;
    float h = cardBounds.height;
    float t = static_cast<float>(GetTime());

    // Hover cool silver-ice rim halo for active folder only
    if (isActive && hoverAmt > 0.02f) {
        unsigned char ga = clampByte(hoverAmt * 48.0f);
        DrawRectangleRounded({ x - 5.0f, liftY - 5.0f, w + 10.0f, h + 10.0f }, 0.03f, 6, Color{ 195, 214, 240, ga });
    }

    // 1. Cast drop shadow on obsidian desk
    DrawRectangleRounded({ x + 7.0f, liftY + 11.0f, w, h }, 0.025f, 6, Color{ 0, 0, 0, 180 });

    // 2. Peeking stacked cool-white archival inner pages (full brightness on all 3 cards)
    Rectangle peekTop = { x + 16.0f, liftY - 5.0f, w - 34.0f, 18.0f };
    DrawRectanglePro({ peekTop.x + peekTop.width * 0.5f, peekTop.y + peekTop.height * 0.5f, peekTop.width, peekTop.height }, { peekTop.width * 0.5f, peekTop.height * 0.5f }, -0.8f, Color{ 200, 208, 220, 215 });

    Rectangle peekRight = { x + w - 8.0f, liftY + 18.0f, 14.0f, h - 42.0f };
    DrawRectangleRounded(peekRight, 0.08f, 4, Color{ 190, 198, 210, 210 });
    DrawLineEx({ x + w + 2.0f, liftY + 26.0f }, { x + w + 2.0f, liftY + h - 30.0f }, 1.0f, Color{ 70, 80, 94, 150 });

    // 3. Right-side gunmetal folder index tab
    Rectangle sideTab = { x + w - 2.0f, liftY + 34.0f, 19.0f, 138.0f };
    Color tabFill = Color{ 34, 39, 48, 255 };
    Color tabLine = Color{ 168, 182, 202, 210 };
    DrawRectangleRounded(sideTab, 0.25f, 4, tabFill);
    DrawRectangleRoundedLinesEx(sideTab, 0.25f, 4, 1.0f, tabLine);

    Vector2 tabSz = MeasureTextEx(labelFont, sideTabLabel.c_str(), 10.0f, 1.4f);
    DrawTextPro(
        labelFont,
        sideTabLabel.c_str(),
        { sideTab.x + 11.0f, sideTab.y + sideTab.height * 0.5f },
        { tabSz.x * 0.5f, tabSz.y * 0.5f },
        90.0f,
        10.0f,
        1.4f,
        Color{ 220, 228, 240, 235 }
    );

    // 4. Cool smoked slate-charcoal archival jacket + fibrous grain
    Rectangle jacket = { x, liftY, w, h };
    Color jacketCol = Color{ 28, 33, 41, 255 };
    DrawRectangleRounded(jacket, 0.022f, 6, jacketCol);

    if (folderGrainTex.id != 0) {
        Rectangle grainBounds = { jacket.x + 3.0f, jacket.y + 3.0f, jacket.width - 6.0f, jacket.height - 6.0f };
        drawTextureCover(folderGrainTex, grainBounds, Color{ 235, 242, 252, 215 });
    }

    // Left spine crease + subtle top moonlit sheen
    DrawRectangleGradientH(static_cast<int>(x), static_cast<int>(liftY + 4), 18, static_cast<int>(h - 8), Color{ 0, 0, 0, 105 }, Color{ 0, 0, 0, 0 });
    DrawLineEx({ x + 11.0f, liftY + 6.0f }, { x + 11.0f, liftY + h - 6.0f }, 1.0f, Color{ 0, 0, 0, 115 });
    DrawLineEx({ x + 12.0f, liftY + 6.0f }, { x + 12.0f, liftY + h - 6.0f }, 1.0f, Color{ 220, 232, 248, 22 });
    DrawRectangleGradientV(static_cast<int>(x + 2), static_cast<int>(liftY + 2), static_cast<int>(w - 4), 110, Color{ 212, 226, 248, 22 }, Color{ 0, 0, 0, 0 });

    // 5. Brushed silver/platinum double-rule frame
    Color outerTrim = (isActive && hoverAmt > 0.35f) ? accentSilverBright : Color{ 158, 172, 192, 225 };
    Color innerTrim = Color{ 108, 120, 138, 185 };
    DrawRectangleRoundedLinesEx(jacket, 0.022f, 6, 1.3f, Color{ 52, 60, 72, 240 });
    drawDoubleFrame({ x + 11.0f, liftY + 11.0f, w - 22.0f, h - 22.0f }, 5.0f, outerTrim, innerTrim);

    // 6. Silver-pinned matte surveillance photograph (no veil or padlock overlay)
    Rectangle printFrame = { x + (w - 196.0f) * 0.5f, liftY + 28.0f, 196.0f, 134.0f };
    DrawRectangleRec({ printFrame.x + 3.0f, printFrame.y + 5.0f, printFrame.width, printFrame.height }, Color{ 0, 0, 0, 150 });
    DrawRectangleRec(printFrame, Color{ 228, 233, 240, 255 });
    DrawRectangleLinesEx(printFrame, 1.0f, Color{ 60, 68, 80, 195 });

    Rectangle photoArea = { printFrame.x + 7.0f, printFrame.y + 7.0f, printFrame.width - 14.0f, printFrame.height - 14.0f };
    DrawRectangleRec(photoArea, Color{ 12, 14, 18, 255 });

    if (photoTex.id != 0) {
        drawTextureCoverTop(photoTex, photoArea, 0.16f, WHITE);
        DrawRectangleGradientV(static_cast<int>(photoArea.x), static_cast<int>(photoArea.y + photoArea.height - 22), static_cast<int>(photoArea.width), 22, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 95 });
    }
    else {
        std::string msg = failReason.empty() ? "Image missing" : failReason;
        drawWrappedTextFont(bodyBoldFont, msg, { photoArea.x + 12.0f, photoArea.y + 26.0f, photoArea.width - 24.0f, 78.0f }, 12, 0.3f, 4.0f, Color{ 168, 178, 194, 225 });
    }
    DrawRectangleLinesEx(photoArea, 0.8f, Color{ 32, 38, 46, 195 });

    drawSilverPin({ printFrame.x + 5.5f, printFrame.y + 5.5f });
    drawSilverPin({ printFrame.x + printFrame.width - 5.5f, printFrame.y + 5.5f });
    drawSilverPin({ printFrame.x + 5.5f, printFrame.y + printFrame.height - 5.5f });
    drawSilverPin({ printFrame.x + printFrame.width - 5.5f, printFrame.y + printFrame.height - 5.5f });

    // 7. Taped cool-vellum name slip (upright bold display font)
    Vector2 nameCenter = { x + w * 0.5f - 2.0f, liftY + 195.0f };
    float nameW = 252.0f;
    float nameH = 40.0f;
    float nameRot = (caseIndex == 0) ? -1.8f : (caseIndex == 1 ? 1.2f : -1.0f);
    Color slipCol = Color{ 230, 235, 242, 255 };

    DrawRectanglePro({ nameCenter.x + 2.0f, nameCenter.y + 4.0f, nameW, nameH }, { nameW * 0.5f, nameH * 0.5f }, nameRot, Color{ 0, 0, 0, 130 });
    DrawRectanglePro({ nameCenter.x, nameCenter.y, nameW, nameH }, { nameW * 0.5f, nameH * 0.5f }, nameRot, slipCol);
    drawRotatedRectLines(nameCenter, nameW, nameH, nameRot, 0.9f, Color{ 98, 108, 124, 145 });

    float titleSpacing = 0.9f;
    float titleSize = static_cast<float>(fitFontSize(displayBoldFont, title, 21, 13, titleSpacing, nameW - 22.0f));
    Vector2 titleSz = MeasureTextEx(displayBoldFont, title.c_str(), titleSize, titleSpacing);
    DrawTextPro(displayBoldFont, title.c_str(), nameCenter, { titleSz.x * 0.5f, titleSz.y * 0.5f }, nameRot, titleSize, titleSpacing, Color{ 16, 20, 26, 255 });

    drawTapeStrip({ nameCenter.x - nameW * 0.44f, nameCenter.y - nameH * 0.42f }, 36.0f, 12.0f, -32.0f);
    drawTapeStrip({ nameCenter.x + nameW * 0.44f, nameCenter.y - nameH * 0.36f }, 34.0f, 12.0f, 28.0f);

    // 8. Secondary taped priority slip
    Vector2 prioCenter = { x + w * 0.5f + 22.0f, liftY + 230.0f };
    float prioW = 192.0f;
    float prioH = 26.0f;
    float prioRot = (caseIndex == 0) ? 1.5f : (caseIndex == 1 ? -1.4f : 1.1f);
    Color prioSlipCol = Color{ 216, 222, 232, 255 };
    Color prioInk = Color{ 176, 32, 48, 255 };

    DrawRectanglePro({ prioCenter.x + 2.0f, prioCenter.y + 3.0f, prioW, prioH }, { prioW * 0.5f, prioH * 0.5f }, prioRot, Color{ 0, 0, 0, 118 });
    DrawRectanglePro({ prioCenter.x, prioCenter.y, prioW, prioH }, { prioW * 0.5f, prioH * 0.5f }, prioRot, prioSlipCol);
    drawRotatedRectLines(prioCenter, prioW, prioH, prioRot, 0.8f, Color{ 98, 108, 124, 140 });

    Vector2 prioSz = MeasureTextEx(labelFont, priorityLabel.c_str(), 12.0f, 1.4f);
    DrawTextPro(labelFont, priorityLabel.c_str(), prioCenter, { prioSz.x * 0.5f, prioSz.y * 0.5f }, prioRot, 12.0f, 1.4f, prioInk);
    drawTapeStrip({ prioCenter.x + prioW * 0.48f, prioCenter.y + 2.0f }, 16.0f, 26.0f, -6.0f);

    // 9. Alias, metadata & preview copy (full brightness on all 3 cards)
    int aliasSize = fitFontSize(bodyBoldFont, aliasText, 14, 11, 0.4f, w - 56.0f);
    drawTextFont(bodyBoldFont, aliasText, x + 28.0f, liftY + 255.0f, aliasSize, 0.4f, Color{ 226, 232, 242, 245 });
    drawTextFont(labelFont, metaText, x + 28.0f, liftY + 277.0f, 11, 1.0f, accentSapphire);
    DrawLineEx({ x + 28.0f, liftY + 295.0f }, { x + w - 28.0f, liftY + 295.0f }, 1.0f, Color{ 118, 130, 148, 105 });

    drawWrappedTextFont(
        bodyFont,
        previewText,
        { x + 28.0f, liftY + 302.0f, w - 56.0f, 52.0f },
        13,
        0.3f,
        4.0f,
        Color{ 216, 224, 236, 240 }
    );

    // 10. Tilted ruby-crimson rubber stamp ("ACTIVE" / "SEALED"), no wax seal on Case #01
    drawRubberStamp({ x + w - 84.0f, liftY + 374.0f }, 104.0f, 26.0f, -6.0f, stampText, Color{ 218, 52, 66, 235 });

    // 11. Action clasp button (padlock remains only on the locked button)
    unsigned char pulse = isActive ? static_cast<unsigned char>(12 + std::sin(t * 3.5f) * 8.0f) : 0;
    outActionClicked = drawButton(
        { x + 26.0f, liftY + 398.0f, w - 52.0f, 34.0f },
        isActive ? "OPEN CASE FILE  >>" : "ACCESS RESTRICTED",
        isActive ? accentRubyDeep : Color{ 26, 30, 36, 255 },
        isActive ? Color{ clampByte(156.0f + pulse), clampByte(38.0f + pulse * 0.5f), 56, 255 } : Color{ 26, 30, 36, 255 },
        mousePos,
        isActive,
        false,
        isActive ? Texture2D{ 0 } : lockIcon
    );
}

// --- FULL-SCREEN LOCATION ATMOSPHERE & SCENE FX ---

void UI::drawVignette() const {
    if (vignetteTex.id != 0) {
        Rectangle src = { 0.0f, 0.0f, static_cast<float>(vignetteTex.width), static_cast<float>(vignetteTex.height) };
        DrawTexturePro(vignetteTex, src, { 0.0f, 0.0f, 1280.0f, 720.0f }, { 0.0f, 0.0f }, 0.0f, WHITE);
    }
    else {
        DrawRectangleGradientV(0, 0, 1280, 95, Color{ 0, 0, 0, 130 }, Color{ 0, 0, 0, 0 });
        DrawRectangleGradientV(0, 625, 1280, 95, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 160 });
        DrawRectangleGradientH(0, 0, 140, 720, Color{ 0, 0, 0, 125 }, Color{ 0, 0, 0, 0 });
        DrawRectangleGradientH(1140, 0, 140, 720, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 125 });
    }
}

void UI::drawFogLayer(Rectangle bounds, float speed, float alphaScale, Color tint) const {
    float t = static_cast<float>(GetTime());
    ensureProceduralClouds();
    if (gCloudLayers[0].id != 0) {
        drawContinuousFogStrip(gCloudLayers[0], bounds, t * speed, Color{ tint.r, tint.g, tint.b, clampByte(alphaScale) });
    }
    else {
        for (int i = 0; i < 4; ++i) {
            float phase = wrap01(t * speed + i * 0.25f);
            float cx = bounds.x + 60.0f + phase * (bounds.width - 120.0f);
            float cy = bounds.y + bounds.height * (0.68f + (i % 2) * 0.12f);
            float fade = std::max(0.0f, std::sin(phase * 3.14159f));
            unsigned char a = clampByte(fade * alphaScale * 0.70f);
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), 95.0f, 22.0f, Color{ tint.r, tint.g, tint.b, a });
        }
    }
}

void UI::drawAtmosphere(int locationIndex, bool inCasePlay) const {
    float t = static_cast<float>(GetTime());

    DrawRectangleGradientV(0, 0, 1280, 720, Color{ 16, 20, 26, 255 }, Color{ 7, 9, 13, 255 });

    Texture2D bg = { 0 };
    unsigned char bgAlpha = 215;
    unsigned char scrimAlpha = 88;

    if (inCasePlay && locationIndex >= 0 && locationIndex < 4 && locationBgs[locationIndex].id != 0) {
        bg = locationBgs[locationIndex];
        bgAlpha = 225;
        scrimAlpha = 88;
    }
    else if (!inCasePlay && archiveBg.id != 0) {
        bg = archiveBg;
        bgAlpha = 165;
        scrimAlpha = 112;
    }

    if (bg.id != 0) {
        float texW = static_cast<float>(bg.width);
        float texH = static_cast<float>(bg.height);
        float zoom = 1.03f + std::sin(t * 0.28f) * 0.014f;
        float coverScale = std::max(1280.0f / texW, 720.0f / texH) * zoom;
        float drawW = texW * coverScale;
        float drawH = texH * coverScale;
        Rectangle src = { 0.0f, 0.0f, texW, texH };
        Rectangle dst = { (1280.0f - drawW) * 0.5f, (720.0f - drawH) * 0.5f, drawW, drawH };
        DrawTexturePro(bg, src, dst, { 0.0f, 0.0f }, 0.0f, Color{ 240, 245, 255, bgAlpha });
        DrawRectangle(0, 0, 1280, 720, Color{ 10, 13, 18, scrimAlpha });
    }

    // Counter-drifting parallax fog clouds across archive & gameplay (no frozen center circle glow)
    // Counter-drifting parallax fog clouds across archive & gameplay (3 distinct procedural layers)
    ensureProceduralClouds();
    if (inCasePlay) {
        drawContinuousFogStrip(gCloudLayers[0], { 0.0f, 92.0f, 1280.0f, 200.0f }, t * 0.072f, Color{ 208, 220, 238, clampByte(38.0f) });
    }
    drawContinuousFogStrip(gCloudLayers[1], { 0.0f, 260.0f, 1280.0f, 440.0f }, -t * 0.055f, Color{ 196, 210, 230, clampByte(inCasePlay ? 62.0f : 78.0f) });
    drawContinuousFogStrip(gCloudLayers[2], { 0.0f, 410.0f, 1280.0f, 310.0f }, t * 0.095f, Color{ 226, 236, 250, clampByte(inCasePlay ? 50.0f : 64.0f) });
    for (int i = 0; i < 44; ++i) {
        float seed = static_cast<float>(i * 73 + 19);
        float x = std::fmod(seed * 31.7f + t * (12.0f + (i % 5) * 3.5f), 1280.0f);
        float y = std::fmod(seed * 19.3f + t * (22.0f + (i % 7) * 5.0f), 720.0f);
        unsigned char alpha = static_cast<unsigned char>(18 + (i % 4) * 7);
        if (i % 3 == 0) {
            DrawCircle(static_cast<int>(x), static_cast<int>(y), 1.4f, Color{ 212, 224, 242, alpha });
        }
        else {
            DrawLineEx({ x, y }, { x - 2.5f, y + 13.0f }, 1.0f, Color{ 170, 184, 204, static_cast<unsigned char>(alpha / 2) });
        }
    }

    drawVignette();
}

void UI::drawLocationSceneFX(Rectangle bounds, int locationIndex) const {
    float t = static_cast<float>(GetTime());

    if (locationIndex == 0) {
        // SAFEHOUSE: Desk lamp flicker (+ fx_candle_sheet), coffee steam (+ fx_steam_sheet), window rain
        float flicker = 0.85f + 0.10f * std::sin(t * 6.8f) + 0.05f * std::sin(t * 14.3f);
        Vector2 lampPos = { bounds.x + bounds.width * 0.25f, bounds.y + bounds.height * 0.56f };

        BeginBlendMode(BLEND_ADDITIVE);
        if (fxCandleSheet.id != 0) {
            drawSpriteFrame(fxCandleSheet, 6, 8.0f, { lampPos.x - 32.0f, lampPos.y - 36.0f, 64.0f, 64.0f }, Color{ 255, 226, 178, 175 });
        }
        DrawCircleGradient(lampPos, 74.0f * flicker, Color{ 245, 188, 102, clampByte(50.0f * flicker) }, Color{ 0, 0, 0, 0 });
        DrawCircleGradient(lampPos, 24.0f, Color{ 255, 228, 168, clampByte(54.0f * flicker) }, Color{ 0, 0, 0, 0 });
        EndBlendMode();

        Vector2 steamBase = { bounds.x + bounds.width * 0.33f, bounds.y + bounds.height * 0.68f };
        if (fxSteamSheet.id != 0) {
            drawSpriteFrame(fxSteamSheet, 8, 7.0f, { steamBase.x - 28.0f, steamBase.y - 54.0f, 56.0f, 56.0f }, Color{ 230, 238, 248, 130 });
        }
        else {
            for (int i = 0; i < 4; ++i) {
                float p = std::fmod(t * 0.38f + i * 0.25f, 1.0f);
                float sx = steamBase.x + std::sin(t * 2.1f + i * 1.9f) * (3.0f + p * 7.0f);
                float sy = steamBase.y - p * 44.0f;
                float fade = std::max(0.0f, std::sin(p * 3.14159f));
                DrawCircleV({ sx, sy }, 3.5f + p * 6.5f, Color{ 230, 236, 244, clampByte(fade * 36.0f) });
            }
        }

        for (int r = 0; r < 10; ++r) {
            float rx = bounds.x + 14.0f + std::fmod(r * 19.0f, 108.0f);
            float ry = bounds.y + std::fmod(t * (38.0f + (r % 3) * 14.0f) + r * 27.0f, bounds.height - 16.0f);
            DrawLineEx({ rx, ry }, { rx - 1.5f, ry + 11.0f }, 1.0f, Color{ 205, 218, 236, 36 });
        }
    }
    else if (locationIndex == 1) {
        // NGO HQ: Cool sweeping searchlight + full-width mid-layer haze
        ensureProceduralClouds();
        drawContinuousFogStrip(gCloudLayers[1], { bounds.x, bounds.y + 8.0f, bounds.width, bounds.height - 12.0f }, t * 0.045f, Color{ 200, 212, 228, 34 });

        float sweepX = bounds.x + bounds.width * 0.42f + std::sin(t * 0.65f) * 80.0f;
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTriangle(
            { sweepX, bounds.y + 2.0f },
            { sweepX - 52.0f, bounds.y + bounds.height - 2.0f },
            { sweepX + 38.0f, bounds.y + bounds.height - 2.0f },
            Color{ 185, 210, 245, 18 }
        );
        EndBlendMode();
    }
    else if (locationIndex == 2) {
        // DOCKS (Pier 9): Layered harbor fog (+ fx_steam_sheet) + pulsing crane beacon (+ fx_beacon_sheet)
        ensureProceduralClouds();
        drawContinuousFogStrip(gCloudLayers[0], { bounds.x, bounds.y + 18.0f, bounds.width, bounds.height - 18.0f }, t * 0.042f, Color{ 184, 200, 222, 42 });
        drawContinuousFogStrip(gCloudLayers[2], { bounds.x, bounds.y + 18.0f, bounds.width, bounds.height - 18.0f }, 0.35f - t * 0.068f, Color{ 214, 226, 242, 32 });
        if (fxSteamSheet.id != 0) {
            drawSpriteFrame(fxSteamSheet, 8, 5.0f, { bounds.x + 80.0f, bounds.y + 24.0f, 84.0f, 84.0f }, Color{ 210, 224, 242, 75 });
        }

        float pulse = 0.5f + 0.5f * std::sin(t * 3.1f);
        float glow = std::pow(pulse, 3.0f);
        Vector2 beaconPos = { bounds.x + bounds.width * 0.45f, bounds.y + bounds.height * 0.34f };

        BeginBlendMode(BLEND_ADDITIVE);
        if (fxBeaconSheet.id != 0) {
            drawSpriteFrame(fxBeaconSheet, 6, 6.0f, { beaconPos.x - 28.0f, beaconPos.y - 28.0f, 56.0f, 56.0f }, Color{ 255, 165, 155, 195 });
        }
        DrawCircleGradient(beaconPos, 24.0f + glow * 16.0f, Color{ 235, 72, 68, clampByte(35.0f + glow * 105.0f) }, Color{ 0, 0, 0, 0 });
        DrawCircleV(beaconPos, 2.2f + glow * 1.4f, Color{ 255, 185, 165, clampByte(120.0f + glow * 135.0f) });
        EndBlendMode();
    }
    else {
        // AIRPORT: Horizon strobes + tactical radar (+ fx_radar_sheet)
        BeginBlendMode(BLEND_ADDITIVE);
        for (int b = 0; b < 5; ++b) {
            float bx = bounds.x + 32.0f + b * 62.0f;
            float by = bounds.y + bounds.height * 0.62f + (b % 2) * 5.0f;
            float s = std::max(0.0f, std::sin(t * 3.8f + b * 1.3f));
            float strobe = std::pow(s, 10.0f);
            Color col = (b % 3 == 0) ? Color{ 255, 175, 105, clampByte(40.0f + strobe * 195.0f) }
            : Color{ 95, 195, 255, clampByte(30.0f + strobe * 185.0f) };
            DrawCircleGradient({ bx, by }, 11.0f + strobe * 12.0f, col, Color{ 0, 0, 0, 0 });
            DrawCircleV({ bx, by }, 1.6f + strobe * 1.1f, Color{ 255, 255, 255, clampByte(90.0f + strobe * 165.0f) });
        }
        EndBlendMode();

        Vector2 rc = { bounds.x + bounds.width - 48.0f, bounds.y + 46.0f };
        float radius = 32.0f;
        DrawCircleV(rc, radius + 2.0f, Color{ 8, 12, 18, 175 });
        if (fxRadarSheet.id != 0) {
            BeginBlendMode(BLEND_ADDITIVE);
            drawSpriteFrame(fxRadarSheet, 8, 9.0f, { rc.x - radius - 2.0f, rc.y - radius - 2.0f, (radius + 2.0f) * 2.0f, (radius + 2.0f) * 2.0f }, Color{ 100, 232, 165, 210 });
            EndBlendMode();
        }
        else {
            DrawCircleLines(static_cast<int>(rc.x), static_cast<int>(rc.y), radius, Color{ 196, 212, 232, 130 });
            DrawCircleLines(static_cast<int>(rc.x), static_cast<int>(rc.y), radius * 0.66f, Color{ 196, 212, 232, 70 });
            DrawCircleLines(static_cast<int>(rc.x), static_cast<int>(rc.y), radius * 0.33f, Color{ 196, 212, 232, 55 });
            DrawLineEx({ rc.x - radius, rc.y }, { rc.x + radius, rc.y }, 1.0f, Color{ 196, 212, 232, 48 });
            DrawLineEx({ rc.x, rc.y - radius }, { rc.x, rc.y + radius }, 1.0f, Color{ 196, 212, 232, 48 });

            float angleDeg = std::fmod(t * 95.0f, 360.0f);
            BeginBlendMode(BLEND_ADDITIVE);
            for (int s = 0; s < 10; ++s) {
                float a0 = angleDeg - s * 4.5f;
                float a1 = a0 - 4.8f;
                DrawCircleSector(rc, radius - 1.0f, a1, a0, 8, Color{ 64, 214, 140, static_cast<unsigned char>((10 - s) * 7) });
            }
            float rad = angleDeg * 0.01745329f;
            DrawLineEx(rc, { rc.x + std::cos(rad) * (radius - 1.0f), rc.y + std::sin(rad) * (radius - 1.0f) }, 1.5f, Color{ 165, 255, 200, 210 });

            const float blipAngles[2] = { 42.0f, 218.0f };
            const float blipDists[2] = { 0.56f, 0.78f };
            for (int p = 0; p < 2; ++p) {
                float diff = std::fmod(angleDeg - blipAngles[p] + 360.0f, 360.0f);
                float blipFade = std::max(0.0f, 1.0f - diff / 190.0f);
                float brad = blipAngles[p] * 0.01745329f;
                Vector2 bp = { rc.x + std::cos(brad) * radius * blipDists[p], rc.y + std::sin(brad) * radius * blipDists[p] };
                DrawCircleV(bp, 2.2f, Color{ 238, 198, 118, clampByte(blipFade * 235.0f) });
            }
            EndBlendMode();
        }
    }
}

void UI::getActivePortrait(int locationIndex, int hoveredAction, Texture2D& outTex, std::string& outCaption) const {
    outTex = { 0 };
    outCaption = "";

    if (locationIndex == 0) {
        outTex = charVictorTex;
        outCaption = "VICTOR";
    }
    else if (locationIndex == 1) {
        if (hoveredAction == 0 && charKatrinaTex.id != 0) {
            outTex = charKatrinaTex;
            outCaption = "KATRINA";
        }
        else if (hoveredAction == 2 && charVictorTex.id != 0) {
            outTex = charVictorTex;
            outCaption = "VICTOR";
        }
        else {
            outTex = (charReceptionistTex.id != 0) ? charReceptionistTex : charKatrinaTex;
            outCaption = (charReceptionistTex.id != 0) ? "RECEPTION" : "KATRINA";
        }
    }
    else if (locationIndex == 2) {
        if (hoveredAction == 2 && charVictorTex.id != 0) {
            outTex = charVictorTex;
            outCaption = "VICTOR";
        }
        else {
            outTex = charDockworkerTex;
            outCaption = "DOCKWORKER";
        }
    }
    else {
        if (hoveredAction == 0 && charKatrinaTex.id != 0) {
            outTex = charKatrinaTex;
            outCaption = "KATRINA";
        }
        else if (hoveredAction == 2 && charVictorTex.id != 0) {
            outTex = charVictorTex;
            outCaption = "VICTOR";
        }
        else {
            outTex = (charCustomsTex.id != 0) ? charCustomsTex : charKatrinaTex;
            outCaption = (charCustomsTex.id != 0) ? "CUSTOMS" : "KATRINA";
        }
    }
}

void UI::drawPortraitInset(Rectangle frame, Texture2D portrait, const std::string& caption, Color accentCol) const {
    if (portrait.id == 0) return;

    DrawRectangleRec({ frame.x + 2.0f, frame.y + 3.0f, frame.width, frame.height }, Color{ 0, 0, 0, 155 });
    DrawRectangleRec(frame, Color{ 218, 224, 234, 245 });
    DrawRectangleLinesEx(frame, 1.0f, accentCol);

    Rectangle photo = { frame.x + 3.0f, frame.y + 3.0f, frame.width - 6.0f, frame.height - 19.0f };
    DrawRectangleRec(photo, Color{ 12, 15, 20, 255 });
    drawTextureCoverTop(portrait, photo, 0.12f, WHITE);

    int capSize = fitFontSize(labelFont, caption, 9, 7, 0.5f, frame.width - 6.0f);
    float capW = measureTextFont(labelFont, caption, capSize, 0.5f);
    drawTextFont(labelFont, caption, frame.x + (frame.width - capW) * 0.5f, frame.y + frame.height - 13.0f, capSize, 0.5f, Color{ 18, 22, 28, 255 });
}

bool UI::drawButton(Rectangle bounds, const std::string& label, Color baseColor, Color hoverColor, Vector2 mousePos, bool enabled, bool pulseHighlight, Texture2D leftIcon) {
    bool hovered = enabled && CheckCollisionPointRec(mousePos, bounds);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
    float t = static_cast<float>(GetTime());

    if (enabled && pulseHighlight) {
        unsigned char glowA = clampByte(58.0f + std::sin(t * 5.0f) * 35.0f);
        DrawRectangleRounded({ bounds.x - 4.0f, bounds.y - 4.0f, bounds.width + 8.0f, bounds.height + 8.0f }, 0.14f, 6, Color{ 130, 192, 255, glowA });
    }

    Color fill = !enabled ? Color{ 22, 25, 31, 255 } : (hovered ? hoverColor : baseColor);
    Color border = !enabled ? Color{ 48, 54, 64, 255 } : ((hovered || pulseHighlight) ? accentSilverBright : Color{ 118, 132, 152, 225 });
    Color txtCol = !enabled ? Color{ 98, 106, 120, 255 } : textLight;

    if (enabled) {
        DrawRectangleRounded({ bounds.x + 2.0f, bounds.y + 3.0f, bounds.width, bounds.height }, 0.12f, 6, Color{ 0, 0, 0, 120 });
    }

    DrawRectangleRounded(bounds, 0.12f, 6, fill);

    if (enabled) {
        DrawRectangleGradientV(
            static_cast<int>(bounds.x + 2),
            static_cast<int>(bounds.y + 2),
            static_cast<int>(bounds.width - 4),
            static_cast<int>(bounds.height * 0.48f),
            Color{ 235, 244, 255, hovered ? static_cast<unsigned char>(28) : static_cast<unsigned char>(13) },
            Color{ 235, 244, 255, 0 }
        );
    }

    DrawRectangleRoundedLinesEx(bounds, 0.12f, 6, (hovered || pulseHighlight) ? 1.8f : 1.2f, border);

    float iconSpace = (leftIcon.id != 0) ? 22.0f : 0.0f;
    float availW = std::max(24.0f, bounds.width - iconSpace - 16.0f);
    int fontSize = fitFontSize(labelFont, label, 13, 9, 0.9f, availW);
    float textWidth = measureTextFont(labelFont, label, fontSize, 0.9f);
    float totalW = textWidth + iconSpace;
    float startX = bounds.x + (bounds.width - totalW) * 0.5f;
    float textY = bounds.y + (bounds.height - static_cast<float>(fontSize)) * 0.5f;

    if (leftIcon.id != 0) {
        drawTextureFit(leftIcon, { startX, bounds.y + (bounds.height - 16.0f) * 0.5f, 16.0f, 16.0f }, txtCol);
    }
    drawTextFont(labelFont, label, startX + iconSpace, textY, fontSize, 0.9f, txtCol);

    return clicked;
}

bool UI::drawAudioToggle(Rectangle bounds, Vector2 mousePos, bool enabled) {
    bool hovered = enabled && CheckCollisionPointRec(mousePos, bounds);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

    if (clicked) {
        audioMuted = !audioMuted;
        SetMasterVolume(audioMuted ? 0.0f : 1.0f);
    }

    Color fill = !enabled ? Color{ 20, 24, 30, 210 } : (hovered ? Color{ 42, 49, 60, 255 } : Color{ 26, 31, 39, 255 });
    Color border = !enabled ? Color{ 48, 55, 66, 200 } : (hovered ? accentSilverBright : (audioMuted ? accentRuby : panelBorder));
    Color iconCol = !enabled ? Color{ 96, 106, 120, 180 } : (audioMuted ? accentRuby : (hovered ? accentSilverBright : textLight));

    DrawRectangleRounded(bounds, 0.14f, 6, fill);
    DrawRectangleRoundedLinesEx(bounds, 0.14f, 6, hovered ? 1.7f : 1.2f, border);

    Texture2D tex = audioMuted ? audioIcons[1] : audioIcons[0];
    if (tex.id != 0) {
        drawTextureFit(tex, { bounds.x + 9.0f, bounds.y + 9.0f, bounds.width - 18.0f, bounds.height - 18.0f }, iconCol);
    }
    else {
        float cx = bounds.x + 14.0f;
        float cy = bounds.y + bounds.height * 0.5f;
        DrawRectangleRec({ cx - 4.0f, cy - 4.0f, 5.0f, 8.0f }, iconCol);
        DrawTriangle({ cx + 1.0f, cy - 4.0f }, { cx + 1.0f, cy + 4.0f }, { cx + 7.0f, cy + 8.0f }, iconCol);
        DrawTriangle({ cx + 1.0f, cy - 4.0f }, { cx + 7.0f, cy + 8.0f }, { cx + 7.0f, cy - 8.0f }, iconCol);
        if (audioMuted) {
            DrawLineEx({ cx + 10.0f, cy - 4.0f }, { cx + 17.0f, cy + 4.0f }, 2.0f, iconCol);
            DrawLineEx({ cx + 17.0f, cy - 4.0f }, { cx + 10.0f, cy + 4.0f }, 2.0f, iconCol);
        }
        else {
            DrawLineEx({ cx + 11.0f, cy - 3.0f }, { cx + 11.0f, cy + 3.0f }, 1.8f, iconCol);
            DrawLineEx({ cx + 15.0f, cy - 6.0f }, { cx + 15.0f, cy + 6.0f }, 1.8f, iconCol);
        }
    }

    return clicked;
}

bool UI::drawActionCard(Rectangle bounds, int index, const std::string& title, const std::string& tag, Color tagColor, Texture2D icon, Vector2 mousePos, bool enabled, float dt, bool& outHovered) {
    bool hovered = enabled && CheckCollisionPointRec(mousePos, bounds);
    outHovered = hovered;
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

    float target = hovered ? 1.0f : 0.0f;
    actionHoverAnim[index] += (target - actionHoverAnim[index]) * std::min(1.0f, dt * 14.0f);
    float anim = actionHoverAnim[index];

    Rectangle card = { bounds.x + anim * 5.0f, bounds.y, bounds.width - anim * 5.0f, bounds.height };

    DrawRectangleRounded({ card.x + 2.0f, card.y + 3.0f, card.width, card.height }, 0.10f, 6, Color{ 0, 0, 0, 120 });

    Color fill = !enabled ? Color{ 22, 26, 32, 235 } : Color{
        clampByte(28.0f + anim * 16.0f),
        clampByte(34.0f + anim * 18.0f),
        clampByte(43.0f + anim * 22.0f),
        235
    };
    Color border = !enabled ? Color{ 48, 55, 66, 255 } : (hovered ? accentSilverBright : Color{ 74, 86, 102, 255 });

    DrawRectangleRounded(card, 0.10f, 6, fill);
    DrawRectangleRoundedLinesEx(card, 0.10f, 6, hovered ? 1.8f : 1.1f, border);

    Color stripe = !enabled ? Color{ 62, 70, 82, 255 } : (hovered ? accentSilverBright : tagColor);
    DrawRectangleRounded({ card.x + 5.0f, card.y + 7.0f, 4.0f, card.height - 14.0f }, 0.5f, 4, stripe);

    std::string numStr = "0" + std::to_string(index + 1);
    drawTextFont(labelFont, numStr, card.x + 15.0f, card.y + 16.0f, 13, 0.6f, hovered ? accentSilverBright : textMuted);

    float titleX = card.x + 42.0f;
    if (icon.id != 0) {
        Color iconTint = !enabled ? Color{ 96, 106, 120, 200 } : (hovered ? accentSilverBright : tagColor);
        drawTextureFit(icon, { card.x + 39.0f, card.y + 13.0f, 22.0f, 22.0f }, iconTint);
        titleX = card.x + 69.0f;
    }

    float tagW = measureTextFont(labelFont, tag, 11, 0.9f) + 18.0f;
    float tagX = card.x + card.width - tagW - 12.0f;
    float maxTitleW = std::max(40.0f, tagX - titleX - 10.0f);
    Font titleFont = hovered ? bodyBoldFont : bodyFont;
    int titleSize = fitFontSize(titleFont, title, 16, 11, 0.6f, maxTitleW);
    drawTextFont(titleFont, title, titleX, card.y + (card.height - static_cast<float>(titleSize)) * 0.5f, titleSize, 0.6f, enabled ? textLight : textMuted);

    drawBadge(
        tagX,
        card.y + (card.height - 22.0f) * 0.5f,
        tag,
        Color{ tagColor.r, tagColor.g, tagColor.b, 42 },
        Color{ tagColor.r, tagColor.g, tagColor.b, 195 },
        enabled ? textLight : textMuted
    );

    return clicked;
}

void UI::drawStatMeter(Rectangle bounds, const std::string& label, float smoothVal, int targetVal, int maxVal, Color fillColor, Texture2D icon, int goalMark, bool dangerPulse) const {
    float clamped = std::max(0.0f, std::min(smoothVal, static_cast<float>(maxVal)));
    float ratio = maxVal > 0 ? clamped / static_cast<float>(maxVal) : 0.0f;
    float t = static_cast<float>(GetTime());

    float labelX = bounds.x;
    float iconOffset = 0.0f;
    if (icon.id != 0) {
        drawTextureFit(icon, { bounds.x, bounds.y - 21.0f, 16.0f, 16.0f }, WHITE);
        labelX += 20.0f;
        iconOffset = 20.0f;
    }

    std::string valStr = std::to_string(targetVal) + "%";
    float valW = measureTextFont(labelFont, valStr, 12, 0.6f);
    float maxLabelW = std::max(28.0f, bounds.width - iconOffset - valW - 8.0f);
    int labelSize = fitFontSize(labelFont, label, 10, 8, 0.7f, maxLabelW);

    drawTextFont(labelFont, label, labelX, bounds.y - 17.0f + (10 - labelSize) * 0.5f, labelSize, 0.7f, textMuted);
    drawTextFont(labelFont, valStr, bounds.x + bounds.width - valW, bounds.y - 18.0f, 12, 0.6f, textLight);

    if (dangerPulse && targetVal >= 65) {
        unsigned char pulseAlpha = clampByte(55.0f + std::sin(t * 6.0f) * 40.0f);
        DrawRectangleRounded({ bounds.x - 3.0f, bounds.y - 3.0f, bounds.width + 6.0f, bounds.height + 6.0f }, 0.2f, 6, Color{ 226, 56, 68, pulseAlpha });
    }

    DrawRectangleRounded(bounds, 0.2f, 6, Color{ 10, 12, 16, 255 });

    if (ratio > 0.01f) {
        float fillW = std::max(8.0f, bounds.width * ratio);
        DrawRectangleRounded({ bounds.x, bounds.y, fillW, bounds.height }, 0.2f, 6, fillColor);
        DrawRectangleGradientV(
            static_cast<int>(bounds.x + 2),
            static_cast<int>(bounds.y + 1),
            static_cast<int>(fillW - 4),
            static_cast<int>(bounds.height * 0.5f),
            Color{ 255, 255, 255, 62 },
            Color{ 255, 255, 255, 0 }
        );
    }

    if (goalMark > 0 && goalMark < maxVal) {
        float markX = bounds.x + bounds.width * (static_cast<float>(goalMark) / static_cast<float>(maxVal));
        DrawLineEx({ markX, bounds.y - 2.0f }, { markX, bounds.y + bounds.height + 2.0f }, 2.2f, accentAmber);
    }

    DrawRectangleRoundedLinesEx(bounds, 0.2f, 6, 1.2f, Color{ 82, 94, 112, 255 });
}

void UI::drawActionPips(float x, float y, int currentAP, int maxAP) const {
    const std::string apLabel = "ACTION POINTS";
    float apLabelW = measureTextFont(labelFont, apLabel, 10, 0.7f);
    drawTextFont(labelFont, apLabel, x, y + 4.0f, 10, 0.7f, textMuted);

    float tilesStartX = x + apLabelW + 10.0f;
    for (int i = 0; i < maxAP; ++i) {
        bool active = (i < currentAP);
        float tileSize = 24.0f;
        float tx = tilesStartX + i * 29.0f;
        float ty = y - 2.0f;
        Rectangle tile = { tx, ty, tileSize, tileSize };

        if (active) {
            DrawRectangleRounded({ tx - 1.5f, ty - 1.5f, tileSize + 3.0f, tileSize + 3.0f }, 0.22f, 4, Color{ 195, 212, 236, 70 });
        }
        DrawRectangleRounded(tile, 0.20f, 4, active ? Color{ 244, 247, 252, 255 } : Color{ 186, 194, 206, 190 });
        DrawRectangleRoundedLinesEx(tile, 0.20f, 4, active ? 1.4f : 1.0f, active ? Color{ 158, 122, 54, 255 } : Color{ 96, 106, 120, 185 });

        Texture2D pipTex = active ? apIcons[0] : apIcons[1];
        if (pipTex.id != 0) {
            Color ink = active ? Color{ 98, 68, 22, 255 } : Color{ 106, 114, 128, 125 };
            drawTextureFit(pipTex, { tx + 3.0f, ty + 3.0f, tileSize - 6.0f, tileSize - 6.0f }, ink);
        }
        else {
            float cx = tx + tileSize * 0.5f;
            float cy = ty + tileSize * 0.5f;
            Vector2 top = { cx, cy - 6.5f };
            Vector2 right = { cx + 6.5f, cy };
            Vector2 bottom = { cx, cy + 6.5f };
            Vector2 left = { cx - 6.5f, cy };
            if (active) {
                DrawTriangle(top, left, bottom, Color{ 102, 70, 22, 255 });
                DrawTriangle(top, bottom, right, Color{ 138, 98, 34, 255 });
            }
            else {
                DrawTriangleLines(top, left, bottom, Color{ 106, 114, 128, 150 });
                DrawTriangleLines(top, bottom, right, Color{ 106, 114, 128, 150 });
            }
        }
    }
}

std::vector<std::string> UI::wrapTextLines(Font font, const std::string& text, float maxWidth, int fontSize, float spacing) const {
    std::vector<std::string> lines;
    if (maxWidth <= 8.0f) return lines;

    std::istringstream lineStream(text);
    std::string paragraph;
    while (std::getline(lineStream, paragraph)) {
        if (!paragraph.empty() && paragraph.back() == '\r') paragraph.pop_back();
        if (paragraph.empty()) {
            lines.emplace_back("");
            continue;
        }

        std::istringstream wordStream(paragraph);
        std::string word;
        std::string currentLine;
        while (wordStream >> word) {
            std::string testLine = currentLine.empty() ? word : (currentLine + " " + word);
            if (measureTextFont(font, testLine, fontSize, spacing) <= maxWidth) {
                currentLine = testLine;
            }
            else {
                if (!currentLine.empty()) {
                    lines.push_back(currentLine);
                    currentLine.clear();
                }
                // Guard against single oversized word pushing a blank line or overflowing
                if (measureTextFont(font, word, fontSize, spacing) <= maxWidth) {
                    currentLine = word;
                }
                else {
                    std::string chunk;
                    for (char ch : word) {
                        std::string next = chunk + ch;
                        if (!chunk.empty() && measureTextFont(font, next, fontSize, spacing) > maxWidth) {
                            lines.push_back(chunk);
                            chunk = std::string(1, ch);
                        }
                        else {
                            chunk = next;
                        }
                    }
                    currentLine = chunk;
                }
            }
        }
        if (!currentLine.empty()) {
            lines.push_back(currentLine);
        }
    }
    return lines;
}

void UI::drawWrappedTextFont(Font font, const std::string& text, Rectangle bounds, int fontSize, float spacing, float lineGap, Color color) const {
    float cursorY = bounds.y;
    float lineHeight = static_cast<float>(fontSize) + lineGap;
    auto lines = wrapTextLines(font, text, bounds.width, fontSize, spacing);

    for (const auto& line : lines) {
        if (line.empty()) {
            cursorY += lineHeight * 0.5f;
            continue;
        }
        if (cursorY + lineHeight > bounds.y + bounds.height + 2.0f) break;
        drawTextFont(font, line, bounds.x, cursorY, fontSize, spacing, color);
        cursorY += lineHeight;
    }
}

void UI::drawWrappedText(const std::string& text, Rectangle bounds, int fontSize, Color color) const {
    drawWrappedTextFont(bodyFont, text, bounds, fontSize, 0.5f, 5.0f, color);
}

Texture2D UI::getEvidenceIcon(const std::string& title) const {
    std::string lower = toLowerStr(title);
    if (lower.find("ledger") != std::string::npos || lower.find("donor") != std::string::npos) return evLedgerTex;
    if (lower.find("schedule") != std::string::npos || lower.find("dock shipment") != std::string::npos) return evFolderTex;
    if (lower.find("contraband") != std::string::npos) return evManifestTex;
    if (lower.find("flight") != std::string::npos) return evRecordingTex;
    if (lower.find("hangar") != std::string::npos || lower.find("photo") != std::string::npos) return evPhotographTex;
    if (lower.find("customs") != std::string::npos || lower.find("stamp") != std::string::npos) return evFingerprintTex;
    return evFolderTex;
}

void UI::drawScrollableDossier(const CaseFile& caseFile, Rectangle bounds, Vector2 mousePos, bool allowScroll) {
    const auto evidenceList = caseFile.getEvidenceList();
    const float pad = 12.0f;
    const float cardGap = 10.0f;
    const float viewH = bounds.height - pad * 2.0f;
    const float headerH = 30.0f;
    const float baseInnerW = bounds.width - pad * 2.0f;

    const float titleFontSize = 13.0f;
    const float titleSpacing = 0.3f;
    const float titleLineGap = 3.0f;
    const float titleLineH = titleFontSize + titleLineGap;

    const float descFontSize = 11.0f;
    const float descSpacing = 0.25f;
    const float descLineGap = 3.5f;
    const float descLineH = descFontSize + descLineGap;

    std::vector<float> cardHeights;
    std::vector<float> titleBlockHeights;
    std::vector<float> descBlockHeights;
    std::vector<float> strBadgeWidths;

    auto measureLayout = [&](float width) -> float {
        cardHeights.clear();
        titleBlockHeights.clear();
        descBlockHeights.clear();
        strBadgeWidths.clear();

        if (evidenceList.empty()) return viewH;

        float total = headerH;
        cardHeights.reserve(evidenceList.size());
        titleBlockHeights.reserve(evidenceList.size());
        descBlockHeights.reserve(evidenceList.size());
        strBadgeWidths.reserve(evidenceList.size());

        for (const Evidence& ev : evidenceList) {
            std::string strText = "+" + std::to_string(ev.getCaseStrengthValue()) + "%";
            float strW = measureTextFont(labelFont, strText, 11, 0.9f) + 18.0f;
            float titleMaxW = std::max(40.0f, width - 58.0f - strW - 10.0f);
            float descMaxW = std::max(40.0f, width - 20.0f);

            auto titleLines = wrapTextLines(bodyBoldFont, ev.getTitle(), titleMaxW, static_cast<int>(titleFontSize), titleSpacing);
            auto descLines = wrapTextLines(bodyFont, ev.getDescription(), descMaxW, static_cast<int>(descFontSize), descSpacing);

            int tCount = std::max(1, static_cast<int>(titleLines.size()));
            int dCount = static_cast<int>(descLines.size());

            float tH = static_cast<float>(tCount) * titleLineH;
            float topRowH = std::max(42.0f, tH + 17.0f);
            float dH = (dCount > 0) ? (static_cast<float>(dCount) * descLineH) : 0.0f;
            float ch = 10.0f + topRowH + 8.0f + dH + (dCount > 0 ? 10.0f : 0.0f) + 30.0f;

            strBadgeWidths.push_back(strW);
            titleBlockHeights.push_back(tH);
            descBlockHeights.push_back(dH);
            cardHeights.push_back(ch);
            total += ch + cardGap;
        }
        return total;
        };

    bool showScroll = false;
    float innerW = baseInnerW;
    float contentH = measureLayout(innerW);
    if (!evidenceList.empty() && contentH > viewH + 1.0f) {
        showScroll = true;
        innerW = baseInnerW - 10.0f;
        contentH = measureLayout(innerW);
    }

    const float maxScroll = evidenceList.empty() ? 0.0f : std::max(0.0f, contentH - viewH);
    if (evidenceList.empty()) {
        dossierScrollY = 0.0f;
    }
    else {
        if (allowScroll && CheckCollisionPointRec(mousePos, bounds)) {
            dossierScrollY -= GetMouseWheelMove() * 30.0f;
        }
        dossierScrollY = std::max(0.0f, std::min(dossierScrollY, maxScroll));
    }

    const float x = bounds.x + pad;
    float y = bounds.y + pad - dossierScrollY;

    beginVirtualScissor({
        bounds.x + 2.0f,
        bounds.y + 2.0f,
        bounds.width - 4.0f,
        bounds.height - 4.0f
        });

    if (bureauEmblemTex.id != 0) {
        float wmSize = std::min(bounds.width, bounds.height) * 0.62f;
        drawTextureFit(
            bureauEmblemTex,
            { bounds.x + (bounds.width - wmSize) * 0.5f, bounds.y + (bounds.height - wmSize) * 0.5f, wmSize, wmSize },
            Color{ 210, 224, 242, 18 }
        );
    }

    if (evidenceList.empty()) {
        drawBadge(x, y, "0 / 6 LEADS LOGGED", Color{ 72, 166, 248, 32 }, accentSapphire, accentSilverBright);
        y += 30.0f;

        const char* slots[6] = {
            "01  NGO LEDGER",
            "02  DOCK SCHEDULE",
            "03  CRATE MANIFEST",
            "04  FLIGHT #",
            "05  HANGAR PHOTO",
            "06  CUSTOMS STAMP"
        };
        const float gap = 8.0f;
        const float cardW = (innerW - gap) * 0.5f;
        const float cardH = 82.0f;

        for (int s = 0; s < 6; ++s) {
            int col = s % 2;
            int row = s / 2;
            Rectangle slot = { x + col * (cardW + gap), y + row * (cardH + gap), cardW, cardH };
            DrawRectangleRounded(slot, 0.08f, 4, Color{ 16, 20, 28, 200 });
            DrawRectangleRoundedLinesEx(slot, 0.08f, 4, 1.0f, Color{ 74, 88, 108, 155 });
            drawSilverPin({ slot.x + slot.width * 0.5f, slot.y + 8.0f });
            drawTextFont(displayBoldFont, "?", slot.x + slot.width * 0.5f - 6.0f, slot.y + 22.0f, 24, 0.5f, Color{ 118, 134, 158, 115 });

            int lblSz = fitFontSize(labelFont, slots[s], 9, 7, 0.4f, slot.width - 10.0f);
            float lw = measureTextFont(labelFont, slots[s], lblSz, 0.4f);
            drawTextFont(labelFont, slots[s], slot.x + (slot.width - lw) * 0.5f, slot.y + slot.height - 20.0f, lblSz, 0.4f, Color{ 152, 166, 186, 195 });
        }

        float tipY = y + 3.0f * (cardH + gap) + 6.0f;
        drawWrappedTextFont(
            bodyFont,
            "Start at NGO Headquarters to uncover leads and steal Katrina's passkey. Analyze clues at the Safehouse for +5% each.",
            { x + 2.0f, tipY, innerW - 4.0f, 70.0f },
            11,
            0.25f,
            4.0f,
            Color{ 162, 174, 192, 220 }
        );
    }
    else {
        int analyzedCount = static_cast<int>(evidenceList.size()) - countUnanalyzedClues(caseFile);
        std::string summary = std::to_string(evidenceList.size()) + " / 6 LEADS  |  " + std::to_string(analyzedCount) + " ANALYZED";
        drawBadge(x, y, summary, Color{ 72, 166, 248, 32 }, accentSapphire, accentSilverBright);
        y += headerH;

        for (size_t i = 0; i < evidenceList.size(); ++i) {
            const Evidence& ev = evidenceList[i];
            bool analyzed = ev.getIsAnalyzed();
            Color accent = analyzed ? accentEmerald : accentAmber;
            float ch = cardHeights[i];
            float strW = strBadgeWidths[i];
            float tH = titleBlockHeights[i];
            float dH = descBlockHeights[i];

            Rectangle card = { x, y, innerW, ch };
            DrawRectangleRounded(card, 0.06f, 4, Color{ 18, 23, 31, 236 });
            DrawRectangleRoundedLinesEx(card, 0.06f, 4, 1.1f, Color{ accent.r, accent.g, accent.b, 185 });

            Rectangle iconBox = { card.x + 9.0f, card.y + 10.0f, 40.0f, 40.0f };
            DrawRectangleRounded(iconBox, 0.14f, 4, Color{ 12, 16, 22, 240 });
            DrawRectangleRoundedLinesEx(iconBox, 0.14f, 4, 1.0f, Color{ 74, 88, 108, 165 });

            Texture2D evIcon = getEvidenceIcon(ev.getTitle());
            if (evIcon.id != 0) {
                drawTextureFit(evIcon, { iconBox.x + 3.0f, iconBox.y + 3.0f, 34.0f, 34.0f }, WHITE);
            }
            else {
                drawTextFont(labelFont, "0" + std::to_string(i + 1), iconBox.x + 11.0f, iconBox.y + 14.0f, 11, 0.4f, textMuted);
            }

            std::string strText = "+" + std::to_string(ev.getCaseStrengthValue()) + "%";
            drawBadge(
                card.x + card.width - strW - 8.0f,
                card.y + 9.0f,
                strText,
                Color{ 72, 166, 248, 34 },
                accentSapphire,
                accentSilverBright
            );

            float titleMaxW = std::max(40.0f, innerW - 58.0f - strW - 10.0f);
            drawWrappedTextFont(
                bodyBoldFont,
                ev.getTitle(),
                { card.x + 58.0f, card.y + 10.0f, titleMaxW, tH + 2.0f },
                static_cast<int>(titleFontSize),
                titleSpacing,
                titleLineGap,
                textLight
            );

            float catY = card.y + 10.0f + tH + 2.0f;
            int catSize = fitFontSize(labelFont, ev.getCategory(), 9, 7, 0.6f, innerW - 68.0f);
            drawTextFont(labelFont, ev.getCategory(), card.x + 58.0f, catY, catSize, 0.6f, accentSapphire);

            float topRowH = std::max(42.0f, tH + 17.0f);
            float divY = card.y + 10.0f + topRowH + 3.0f;
            DrawLineEx({ card.x + 10.0f, divY }, { card.x + card.width - 10.0f, divY }, 1.0f, Color{ 74, 88, 108, 115 });

            if (dH > 0.0f) {
                drawWrappedTextFont(
                    bodyFont,
                    ev.getDescription(),
                    { card.x + 10.0f, divY + 5.0f, innerW - 20.0f, dH + 2.0f },
                    static_cast<int>(descFontSize),
                    descSpacing,
                    descLineGap,
                    Color{ 204, 214, 228, 235 }
                );
            }

            drawBadge(
                card.x + 10.0f,
                card.y + ch - 30.0f,
                analyzed ? "ANALYZED" : "ANALYZE (+5%)",
                Color{ accent.r, accent.g, accent.b, 38 },
                accent,
                analyzed ? accentEmerald : accentAmber
            );

            y += ch + cardGap;
        }
    }

    EndScissorMode();

    if (showScroll) {
        float trackX = bounds.x + bounds.width - 8.0f;
        float trackY = bounds.y + pad;
        float trackH = viewH;
        float thumbH = std::max(28.0f, trackH * (viewH / contentH));
        float thumbY = trackY + (trackH - thumbH) * (dossierScrollY / maxScroll);
        DrawRectangleRounded({ trackX, trackY, 4.0f, trackH }, 0.5f, 4, Color{ 38, 46, 58, 180 });
        DrawRectangleRounded({ trackX, thumbY, 4.0f, thumbH }, 0.5f, 4, Color{ 168, 184, 206, 210 });
    }
}

void UI::drawLocationScene(Rectangle bounds, int locationIndex, int hoveredAction) const {
    float t = static_cast<float>(GetTime());
    DrawRectangleRec(bounds, Color{ 12, 15, 20, 255 });

    // Prefer dedicated panoramic banner_*, else fall back to full location backdrop
    Texture2D sceneTex = { 0 };
    if (locationIndex >= 0 && locationIndex < 4) {
        sceneTex = (locationBanners[locationIndex].id != 0) ? locationBanners[locationIndex] : locationBgs[locationIndex];
    }

    if (sceneTex.id != 0) {
        drawTextureCover(sceneTex, bounds, WHITE);
    }
    else if (locationIndex == 0) {
        DrawRectangleGradientV(static_cast<int>(bounds.x), static_cast<int>(bounds.y), static_cast<int>(bounds.width), static_cast<int>(bounds.height), Color{ 34, 30, 32, 255 }, Color{ 14, 16, 20, 255 });
        DrawCircleGradient({ bounds.x + bounds.width - 110.0f, bounds.y + 35.0f }, 140.0f, Color{ 210, 190, 145, 55 }, Color{ 0, 0, 0, 0 });
    }
    else if (locationIndex == 1) {
        DrawRectangleGradientV(static_cast<int>(bounds.x), static_cast<int>(bounds.y), static_cast<int>(bounds.width), static_cast<int>(bounds.height), Color{ 24, 30, 42, 255 }, Color{ 12, 15, 21, 255 });
        for (int c = 0; c < 5; ++c) {
            float cx = bounds.x + 40.0f + c * 105.0f;
            DrawRectangleRec({ cx, bounds.y + 12.0f, 18.0f, bounds.height - 12.0f }, Color{ 44, 52, 66, 160 });
            DrawRectangleRec({ cx - 4.0f, bounds.y + 10.0f, 26.0f, 6.0f }, Color{ 178, 194, 214, 90 });
        }
    }
    else if (locationIndex == 2) {
        DrawRectangleGradientV(static_cast<int>(bounds.x), static_cast<int>(bounds.y), static_cast<int>(bounds.width), static_cast<int>(bounds.height), Color{ 18, 26, 36, 255 }, Color{ 10, 14, 20, 255 });
        DrawCircle(static_cast<int>(bounds.x + bounds.width - 120), static_cast<int>(bounds.y + 28), 18.0f, Color{ 220, 232, 248, 190 });
        for (int w = 0; w < 6; ++w) {
            float wy = bounds.y + 68.0f + w * 6.0f;
            float wx = bounds.x + bounds.width - 180.0f + std::sin(t * 2.5f + w) * 14.0f;
            DrawLineEx({ wx, wy }, { wx + 75.0f - w * 8.0f, wy }, 1.5f, Color{ 180, 210, 240, 65 });
        }
    }
    else {
        DrawRectangleGradientV(static_cast<int>(bounds.x), static_cast<int>(bounds.y), static_cast<int>(bounds.width), static_cast<int>(bounds.height), Color{ 20, 24, 32, 255 }, Color{ 11, 13, 18, 255 });
        DrawRectangleRec({ bounds.x + 30.0f, bounds.y + 26.0f, 220.0f, 74.0f }, Color{ 22, 26, 34, 230 });
        DrawRectangleLinesEx({ bounds.x + 30.0f, bounds.y + 26.0f, 220.0f, 74.0f }, 1.5f, Color{ 88, 102, 120, 180 });
    }

    drawLocationSceneFX(bounds, locationIndex);

    // Subtle dark gradient along bottom for readable location name
    DrawRectangleGradientV(
        static_cast<int>(bounds.x),
        static_cast<int>(bounds.y + bounds.height - 48),
        static_cast<int>(bounds.width),
        48,
        Color{ 14, 18, 24, 0 },
        Color{ 12, 16, 22, 225 }
    );

    // Dynamic framed character portrait (avoids radar zone on Airport)
    Texture2D portraitTex = { 0 };
    std::string portraitCap;
    getActivePortrait(locationIndex, hoveredAction, portraitTex, portraitCap);
    float reservedRight = 18.0f;
    if (portraitTex.id != 0) {
        float px = (locationIndex == 3) ? (bounds.x + bounds.width - 164.0f) : (bounds.x + bounds.width - 78.0f);
        Rectangle pFrame = { px, bounds.y + 10.0f, 68.0f, 88.0f };
        drawPortraitInset(pFrame, portraitTex, portraitCap, (locationIndex == 1 && hoveredAction == 0) ? accentRuby : accentSilverBright);
        reservedRight = (bounds.x + bounds.width - px) + 14.0f;
    }
    else if (locationIndex == 3) {
        reservedRight = 96.0f;
    }

    // Diagnostic pill only if primary scene image failed to load/decode
    if (locationIndex >= 0 && locationIndex < 4 && sceneTex.id == 0 && !locFailReasons[locationIndex].empty()) {
        std::string shortReason = locFailReasons[locationIndex];
        std::replace(shortReason.begin(), shortReason.end(), '\n', ' ');
        drawBadge(bounds.x + 10.0f, bounds.y + 10.0f, shortReason, Color{ 18, 22, 28, 215 }, accentRuby, Color{ 246, 178, 184, 255 });
    }

    drawDoubleFrame(bounds, 4.0f, Color{ 170, 184, 204, 220 }, Color{ 98, 112, 130, 150 });

    // Location name auto-fitted strictly left of the portrait / radar inset
    std::string locName = game.getCurrentLocation().getName();
    float maxNameW = std::max(80.0f, bounds.width - reservedRight - 18.0f);
    int nameSize = fitFontSize(displayBoldFont, locName, 23, 14, 0.7f, maxNameW);
    drawTextFont(displayBoldFont, locName, bounds.x + 15.0f, bounds.y + bounds.height - static_cast<float>(nameSize) - 10.0f, nameSize, 0.7f, accentSilverBright);
}

void UI::drawCaseSelectScreen(Vector2 mousePos, float dt) {
    float t = static_cast<float>(GetTime());
    bool active = (inputLockTimer <= 0.0f);

    // ================= FAST 3-LAYER BILLOWING SILVER FOG & CURSIVE HERO HEADER =================
    // Flat top mist fade keeps black cursive ink readable in cloud gaps without a frozen circle blob
    DrawRectangleGradientV(0, 0, 1280, 118, Color{ 188, 200, 218, 112 }, Color{ 188, 200, 218, 0 });

    ensureProceduralClouds();
    drawContinuousFogStrip(gCloudLayers[0], { 0.0f, -8.0f, 1280.0f, 260.0f }, 0.18f - t * 0.068f, Color{ 212, 224, 242, 185 });
    drawContinuousFogStrip(gCloudLayers[1], { 0.0f, -18.0f, 1280.0f, 248.0f }, 0.57f + t * 0.095f, Color{ 234, 242, 252, 210 });
    drawContinuousFogStrip(gCloudLayers[2], { 0.0f, -24.0f, 1280.0f, 228.0f }, t * 0.145f, Color{ 248, 252, 255, 228 });

    if (bureauEmblemTex.id != 0) {
        drawTextureFit(bureauEmblemTex, { 24.0f, 18.0f, 44.0f, 44.0f }, Color{ 24, 30, 40, 215 });
    }
    drawAudioToggle({ 1218.0f, 22.0f, 40.0f, 40.0f }, mousePos, active);

    const std::string heroTitle = "7 Days of Deception";
    float titleW = measureTextFont(titleCursiveFont, heroTitle, titleCursiveSize, titleCursiveSpacing);
    float titleX = (1280.0f - titleW) * 0.5f;
    drawTextFont(titleCursiveFont, heroTitle, titleX, titleCursiveY + 1.0f, titleCursiveSize, titleCursiveSpacing, Color{ 255, 255, 255, 90 });
    drawTextFont(titleCursiveFont, heroTitle, titleX, titleCursiveY, titleCursiveSize, titleCursiveSpacing, Color{ 14, 18, 26, 255 });

    const std::string subTitle = "DETECTIVE BUREAU ARCHIVE  |  SELECT A CASE FILE";
    float subW = measureTextFont(labelFont, subTitle, 11, 1.4f) + 28.0f;
    Rectangle subPill = { (1280.0f - subW) * 0.5f, 112.0f, subW, 24.0f };
    DrawRectangleRounded(subPill, 0.45f, 6, Color{ 14, 18, 26, 205 });
    DrawRectangleRoundedLinesEx(subPill, 0.45f, 6, 1.0f, panelBorder);
    drawTextFont(labelFont, subTitle, subPill.x + 14.0f, subPill.y + 6.0f, 11, 1.4f, accentSilverBright);

    const float cardW = 346.0f;
    const float cardH = 456.0f;
    const float cardY = 166.0f;
    const float gap = 58.0f;
    const float startX = 55.0f;

    Rectangle card0 = { startX, cardY, cardW, cardH };
    Rectangle card1 = { startX + (cardW + gap), cardY, cardW, cardH };
    Rectangle card2 = { startX + (cardW + gap) * 2.0f, cardY, cardW, cardH };

    bool card0Hovered = active && CheckCollisionPointRec(mousePos, card0);
    caseHoverAnim += ((card0Hovered ? 1.0f : 0.0f) - caseHoverAnim) * std::min(1.0f, dt * 12.0f);

    bool openCase0 = false;
    bool dummy1 = false;
    bool dummy2 = false;

    Texture2D case0Photo = (katrinaThumb.id != 0) ? katrinaThumb : charKatrinaTex;
    drawDossierCard(
        card0, 0, true, caseHoverAnim, case0Photo, katrinaFailReason,
        "CASE #01", "Katrina Petrova", "PRIORITY: HIGH",
        "Alias: \"The Collector\"",
        "7 DAYS  |  4 SECTORS  |  6 LEADS",
        "Suspected of laundering stolen antiquities through a charity NGO. Reach 75%+ case strength before Day 7.",
        "ACTIVE", mousePos, openCase0
    );

    drawDossierCard(
        card1, 1, false, 0.0f, lockedCaseThumbs[0], caseFailReasons[0],
        "CASE #02", "The Midnight Alibi", "CLASSIFIED",
        "Overnight Express Inquiry",
        "LOCKED  |  CLEAR CASE #01",
        "A vanished diplomat left only a punched sleeper-car ticket in the rain. Clearance pending.",
        "SEALED", mousePos, dummy1
    );

    drawDossierCard(
        card2, 2, false, 0.0f, lockedCaseThumbs[1], caseFailReasons[1],
        "CASE #03", "Phantom of Pier 4", "CLASSIFIED",
        "Harbor Signal Mystery",
        "LOCKED  |  CLEAR CASE #02",
        "Unmarked vessels answer a dark lighthouse beacon every fogbound Thursday. Clearance pending.",
        "SEALED", mousePos, dummy2
    );

    const std::string footText = "CLICK CASE #01 OR PRESS [ENTER] TO INVESTIGATE  |  [F11] FULLSCREEN";
    int fSize = fitFontSize(labelFont, footText, 10, 8, 0.7f, 1236.0f);
    float fw = measureTextFont(labelFont, footText, fSize, 0.7f);
    drawTextFont(labelFont, footText, (1280.0f - fw) * 0.5f, 668.0f, fSize, 0.7f, textMuted);

    if (active && (openCase0 || (card0Hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
        game.startCase(0);
        resetTransientVisuals();
    }
}

void UI::getActionDetails(int locationIndex, int choice, std::string& outTitle, std::string& outTag, Color& outTagColor, int& outIconIndex) const {
    switch (locationIndex) {
    case 0:
        if (choice == 1) {
            outTitle = "Rest & Recover";
            outTag = "+40 ENERGY";
            outTagColor = accentEmerald;
            outIconIndex = 0;
        }
        else if (choice == 2) {
            outTitle = "Analyze Collected Evidence";
            outTag = "-10 ENERGY | +CASE";
            outTagColor = accentSapphire;
            outIconIndex = 1;
        }
        else {
            outTitle = "Lay Low & Review Case Notes";
            outTag = "-5 SUSPICION";
            outTagColor = accentAmber;
            outIconIndex = 2;
        }
        break;
    case 1:
        if (choice == 1) {
            outTitle = "Sneak into Katrina's Office";
            outTag = "-15 ENERGY | HIGH RISK";
            outTagColor = accentRuby;
            outIconIndex = 3;
        }
        else if (choice == 2) {
            outTitle = "Question the Receptionist";
            outTag = "-10 ENERGY";
            outTagColor = accentSapphire;
            outIconIndex = 4;
        }
        else {
            outTitle = "Blend In & Observe Lobby";
            outTag = "-5 ENERGY | STEALTH";
            outTagColor = accentEmerald;
            outIconIndex = 2;
        }
        break;
    case 2:
        if (choice == 1) {
            outTitle = "Unlock Pier 9 Warehouse";
            outTag = "-20 ENERGY | KEY REQ";
            outTagColor = accentAmber;
            outIconIndex = 3;
        }
        else if (choice == 2) {
            outTitle = "Question Night Dockworker";
            outTag = "-10 ENERGY";
            outTagColor = accentSapphire;
            outIconIndex = 4;
        }
        else {
            outTitle = "Stake Out Smuggling Trucks";
            outTag = "-5 ENERGY | STEALTH";
            outTagColor = accentEmerald;
            outIconIndex = 2;
        }
        break;
    case 3:
        if (choice == 1) {
            outTitle = "Infiltrate Cargo Hangar";
            outTag = "-20 ENERGY | HIGH RISK";
            outTagColor = accentRuby;
            outIconIndex = 3;
        }
        else if (choice == 2) {
            outTitle = "Corner Customs Officer";
            outTag = "-15 ENERGY";
            outTagColor = accentSapphire;
            outIconIndex = 4;
        }
        else {
            outTitle = "Monitor Tarmac Perimeter";
            outTag = "-5 ENERGY | STEALTH";
            outTagColor = accentEmerald;
            outIconIndex = 2;
        }
        break;
    default:
        outTitle = "Investigate Area";
        outTag = "-10 ENERGY";
        outTagColor = accentSapphire;
        outIconIndex = 1;
        break;
    }
}

void UI::resetTransientVisuals() {
    dayBannerTimer = 0.0f;
    lastDaySeen = game.getCurrentDay();
    screenFadeAlpha = 0.9f;
    inputLockTimer = 0.16f;
    dossierScrollY = 0.0f;
    hoveredActionIndex = -1;
    displayEnergy = static_cast<float>(game.getPlayer().getEnergy());
    displayCaseStrength = static_cast<float>(game.getCaseFile().getCaseStrength());
    displaySuspicion = static_cast<float>(game.getCaseFile().getSuspicion());
    cachedLog = game.getLastLogMessage();
    logRevealChars = 0.0f;
    resetStageForGame(game);
}

void UI::updateAndDraw(Vector2 mousePos) {
    float dt = std::min(0.1f, std::max(0.0f, GetFrameTime()));
    float timeSec = static_cast<float>(GetTime());
    if (inputLockTimer > 0.0f) {
        inputLockTimer = std::max(0.0f, inputLockTimer - dt);
    }

    GameState currentState = game.getGameState();
    if (currentState != lastScreenState) {
        screenFadeAlpha = 1.0f;
        inputLockTimer = 0.16f;
        lastScreenState = currentState;
        if (currentState == GameState::CASE_SELECT || currentState == GameState::PLAYING) {
            lastDaySeen = game.getCurrentDay();
            dayBannerTimer = 0.0f;
            dossierScrollY = 0.0f;
            hoveredActionIndex = -1;
            if (currentState == GameState::PLAYING) {
                resetStageForGame(game);
            }
        }
    }
    screenFadeAlpha = std::max(0.0f, screenFadeAlpha - dt * 3.2f);

    bool inCasePlay = (currentState != GameState::CASE_SELECT);
    drawAtmosphere(game.getCurrentLocationIndex(), inCasePlay);

    if (!inCasePlay) {
        drawCaseSelectScreen(mousePos, dt);
        if (screenFadeAlpha > 0.01f) {
            DrawRectangle(0, 0, 1280, 720, Color{ 10, 12, 16, clampByte(screenFadeAlpha * 255.0f) });
        }
        return;
    }

    const Player& player = game.getPlayer();
    const CaseFile& caseFile = game.getCaseFile();
    const auto& locations = game.getLocations();
    const Location& currentLoc = game.getCurrentLocation();
    int locIdx = game.getCurrentLocationIndex();
    bool isPlaying = (currentState == GameState::PLAYING);
    bool controlsActive = isPlaying && (inputLockTimer <= 0.0f);
    bool returnToArchive = false;

    // Advance stage timers
    gStage.leftEnter = clamp01(gStage.leftEnter + dt * 3.2f);
    gStage.rightEnter = clamp01(gStage.rightEnter + dt * 3.2f);
    gStage.speechReveal = std::min(static_cast<float>(gStage.speechText.size()), gStage.speechReveal + dt * 62.0f);
    if (gStage.moodTimer > 0.0f) gStage.moodTimer = std::max(0.0f, gStage.moodTimer - dt);
    if (gStage.shakeTimer > 0.0f) gStage.shakeTimer = std::max(0.0f, gStage.shakeTimer - dt);
    if (gStage.zoomPunch > 0.0f) gStage.zoomPunch = std::max(0.0f, gStage.zoomPunch - dt * 2.5f);
    for (int m = 0; m < 3; ++m) {
        if (gStage.meterPulse[m] > 0.0f) gStage.meterPulse[m] = std::max(0.0f, gStage.meterPulse[m] - dt * 1.4f);
    }
    if (gStage.popup.active) {
        gStage.popup.timer += dt;
        if (gStage.popup.timer >= gStage.popup.maxTimer) gStage.popup.active = false;
    }
    for (size_t i = 0; i < gStage.chips.size(); ) {
        gStage.chips[i].life += dt;
        gStage.chips[i].y -= dt * 32.0f;
        if (gStage.chips[i].life >= gStage.chips[i].maxLife) gStage.chips.erase(gStage.chips.begin() + static_cast<long>(i));
        else ++i;
    }

    // Track location changes cleanly
    if (locIdx != gStage.lastLocIndex) {
        gStage.lastLocIndex = locIdx;
        gStage.showRawLog = false;
        gStage.popup.active = false;
        if (locIdx == 0) {
            setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Back above the jazz club. Good spot to recharge, study leads, or cool the heat.", StageMood::NEUTRAL, {}, {}, true, false);
        }
        else if (locIdx == 1) {
            setStageSpeech(SpeakerSide::RIGHT, "RECEPTIONIST", "Welcome to the Petrova Foundation. Do you have an appointment tonight?", StageMood::NEUTRAL, {}, {}, true, true);
        }
        else if (locIdx == 2) {
            setStageSpeech(SpeakerSide::RIGHT, "DOCKWORKER", "Pier 9 is off-limits after dark. You didn't see me standing out here.", StageMood::NEUTRAL, {}, {}, true, true);
        }
        else {
            setStageSpeech(SpeakerSide::RIGHT, "CUSTOMS", "Private hangar clearance only. Keep moving before patrol checks the tarmac.", StageMood::NEUTRAL, {}, {}, true, true);
        }
    }

    if (game.getCurrentDay() != lastDaySeen) {
        lastDaySeen = game.getCurrentDay();
        if (isPlaying && lastDaySeen > 1) {
            dayBannerTimer = 1.6f;
        }
    }
    if (dayBannerTimer > 0.0f) {
        dayBannerTimer = std::max(0.0f, dayBannerTimer - dt);
    }

    float lerpSpeed = std::min(1.0f, dt * 10.0f);
    displayEnergy += (static_cast<float>(player.getEnergy()) - displayEnergy) * lerpSpeed;
    displayCaseStrength += (static_cast<float>(caseFile.getCaseStrength()) - displayCaseStrength) * lerpSpeed;
    displaySuspicion += (static_cast<float>(caseFile.getSuspicion()) - displaySuspicion) * lerpSpeed;

    std::string currentLog = game.getLastLogMessage();
    if (currentLog != cachedLog) {
        cachedLog = currentLog;
        logRevealChars = 0.0f;
    }
    logRevealChars = std::min(static_cast<float>(cachedLog.size()), logRevealChars + dt * 110.0f);

    // Helper lambda to run an action and trigger motion/dialogue/popups with zero changes to Game.cpp
    auto runActionWithFeedback = [&](int choice) {
        int bEnergy = player.getEnergy();
        int bCase = caseFile.getCaseStrength();
        int bSusp = caseFile.getSuspicion();
        int bEv = caseFile.getEvidenceCount();
        bool bKey = player.hasItem("NGO Passkey");
        int bAp = player.getActionPoints();
        auto bList = caseFile.getEvidenceList();

        game.performAction(choice);

        int dEnergy = player.getEnergy() - bEnergy;
        int dCase = caseFile.getCaseStrength() - bCase;
        int dSusp = caseFile.getSuspicion() - bSusp;
        int dEv = caseFile.getEvidenceCount() - bEv;
        bool gotKey = (!bKey && player.hasItem("NGO Passkey"));
        int dAp = player.getActionPoints() - bAp;
        gStage.showRawLog = false;

        std::vector<std::string> chips;
        std::vector<Color> cColors;
        if (dEnergy != 0) {
            chips.push_back((dEnergy > 0 ? "+" : "") + std::to_string(dEnergy) + " ENERGY");
            cColors.push_back(dEnergy > 0 ? accentEmerald : accentAmber);
            gStage.meterPulse[0] = 1.0f;
            addFloatingChip(chips.back(), cColors.back(), 445.0f, 232.0f);
        }
        if (dCase > 0) {
            chips.push_back("+" + std::to_string(dCase) + "% CASE");
            cColors.push_back(accentSapphire);
            gStage.meterPulse[1] = 1.0f;
            addFloatingChip(chips.back(), accentSapphire, 585.0f, 206.0f);
        }
        if (dSusp != 0) {
            chips.push_back((dSusp > 0 ? "+" : "") + std::to_string(dSusp) + " SUSP");
            cColors.push_back(dSusp > 0 ? accentRuby : accentEmerald);
            gStage.meterPulse[2] = 1.0f;
            addFloatingChip(chips.back(), dSusp > 0 ? accentRuby : accentEmerald, 715.0f, 232.0f);
        }
        if (gotKey) {
            chips.push_back("PASSKEY!");
            cColors.push_back(accentAmber);
        }

        // Trigger Evidence / Passkey slam-in exhibit card
        if (dEv > 0) {
            auto aList = caseFile.getEvidenceList();
            for (const Evidence& ev : aList) {
                bool existed = false;
                for (const Evidence& prev : bList) {
                    if (prev.getTitle() == ev.getTitle()) { existed = true; break; }
                }
                if (!existed) {
                    gStage.popup = { true, false, ev.getTitle(), gotKey ? "CLUE + PASSKEY!" : "EVIDENCE FOUND!", accentSapphire, 0.0f, 2.8f };
                    break;
                }
            }
        }
        else if (gotKey) {
            gStage.popup = { true, true, "NGO Executive Passkey", "KEY ACQUIRED!", accentAmber, 0.0f, 2.6f };
        }

        bool blocked = (dAp == 0 && dEnergy == 0 && dCase == 0 && dSusp == 0 && dEv == 0 && !gotKey);
        if (blocked) {
            std::string line = "Can't pull that off right now. Let's pick another lead.";
            if (player.getActionPoints() <= 0) line = "We're out of Action Points tonight. Wrap up and hit End Day.";
            else if (locIdx == 0 && choice == 1) line = "Already sharp and wide awake. No point wasting tonight sleeping.";
            else if (locIdx == 0 && choice == 2 && caseFile.getEvidenceCount() == 0) line = "Empty corkboard. Need real leads from NGO HQ or the Docks first.";
            else if (locIdx == 0 && choice == 2) line = "Everything pinned here is already analyzed. Time for fresh clues.";
            else if (locIdx == 0 && choice == 3) line = "Heat is already zero. Nobody's watching this apartment tonight.";
            else if (locIdx == 2 && choice == 1 && !player.hasItem("NGO Passkey")) line = "Padlocked tight with an NGO seal. Lift Katrina's passkey at NGO HQ first.";
            else line = "Running on fumes. Head back to the Safehouse for coffee and sleep.";
            setStageSpeech(SpeakerSide::LEFT, "VICTOR", line, StageMood::BLOCKED, { "NO AP LOST" }, { accentAmber }, false, false);
            gStage.shakeTimer = 0.22f;
            gStage.shakePower = 3.5f;
            return;
        }

        // In-character reaction speech & motion
        if (locIdx == 0) {
            if (choice == 1) setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Strong coffee and a few quiet hours. Back in the game.", StageMood::POSITIVE, chips, cColors, false, false);
            else if (choice == 2) setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Wait a second... these signatures connect straight to Pier 9.", StageMood::DISCOVERY, chips, cColors, false, false);
            else setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Stay behind the blinds until the patrol car rolls past.", StageMood::STEALTH, chips, cColors, false, false);
        }
        else if (locIdx == 1) {
            if (choice == 1 && dEv > 0) {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Jackpot - forged donor ledger and a spare passkey inside her desk!", StageMood::DISCOVERY, chips, cColors, true, true);
                gStage.zoomPunch = 0.045f;
            }
            else if (choice == 1) {
                setStageSpeech(SpeakerSide::RIGHT, "KATRINA", "Someone lingered near my office door. Keep an eye on the lobby.", StageMood::RISK_ALERT, chips, cColors, false, true);
                gStage.shakeTimer = 0.35f; gStage.shakePower = 6.5f;
            }
            else if (choice == 2 && dEv > 0) {
                setStageSpeech(SpeakerSide::RIGHT, "RECEPTIONIST", "Keep it down... 'relief crates' leave for Pier 9 every night after midnight.", StageMood::DISCOVERY, chips, cColors, false, true);
                gStage.zoomPunch = 0.03f;
            }
            else if (choice == 2) {
                setStageSpeech(SpeakerSide::RIGHT, "RECEPTIONIST", "I told you everything! Leave before I pick up that phone!", StageMood::RISK_ALERT, chips, cColors, false, true);
                gStage.shakeTimer = 0.32f; gStage.shakePower = 6.0f;
            }
            else {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Smile, blend in, and jot down every courier plate leaving the garage.", StageMood::STEALTH, chips, cColors, false, false);
            }
        }
        else if (locIdx == 2) {
            if (choice == 1 && dEv > 0) {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Stolen museum pieces packed inside 'charity aid' crates. Got it on film.", StageMood::DISCOVERY, chips, cColors, true, false);
                gStage.zoomPunch = 0.045f;
            }
            else if (choice == 1) {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Warehouse is empty - flashlight nearly gave me away!", StageMood::RISK_ALERT, chips, cColors, false, false);
                gStage.shakeTimer = 0.30f; gStage.shakePower = 5.5f;
            }
            else if (choice == 2 && dEv > 0) {
                setStageSpeech(SpeakerSide::RIGHT, "DOCKWORKER", "Take this manifest and run. Her last cargo flight leaves Day 7!", StageMood::DISCOVERY, chips, cColors, false, true);
                gStage.zoomPunch = 0.03f;
            }
            else if (choice == 2) {
                setStageSpeech(SpeakerSide::RIGHT, "DOCKWORKER", "Get lost before her men spot us talking!", StageMood::RISK_ALERT, chips, cColors, false, true);
                gStage.shakeTimer = 0.30f; gStage.shakePower = 5.5f;
            }
            else {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Fog's thick enough to disappear in. Tracking every truck into Pier 9.", StageMood::STEALTH, chips, cColors, false, false);
            }
        }
        else {
            if (choice == 1 && dEv > 0) {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Forged diplomatic seals right on the jet manifest. We've got her.", StageMood::DISCOVERY, chips, cColors, true, true);
                gStage.zoomPunch = 0.05f;
            }
            else if (choice == 1) {
                setStageSpeech(SpeakerSide::RIGHT, "KATRINA", "Floodlights on the hangar - now! Nobody touches that aircraft.", StageMood::RISK_ALERT, chips, cColors, false, true);
                gStage.shakeTimer = 0.38f; gStage.shakePower = 7.0f;
            }
            else if (choice == 2 && dEv > 0) {
                setStageSpeech(SpeakerSide::RIGHT, "CUSTOMS", "Alright, alright - she paid me off! Here's the stamped NGO clearance.", StageMood::DISCOVERY, chips, cColors, false, true);
                gStage.zoomPunch = 0.03f;
            }
            else if (choice == 2) {
                setStageSpeech(SpeakerSide::RIGHT, "CUSTOMS", "Security! Somebody's trying to shake down the checkpoint!", StageMood::RISK_ALERT, chips, cColors, false, true);
                gStage.shakeTimer = 0.34f; gStage.shakePower = 6.5f;
            }
            else {
                setStageSpeech(SpeakerSide::LEFT, "VICTOR", "Rain's freezing, but I've got the tail number and departure window.", StageMood::STEALTH, chips, cColors, false, false);
            }
        }
        };

    // Helper lambda for advancing day with stage reaction
    auto runNextDayWithFeedback = [&]() {
        bool airportWasLocked = !locations[3]->getIsUnlocked();
        game.nextDay();
        if (game.getGameState() == GameState::PLAYING) {
            bool justUnlocked = airportWasLocked && locations[3]->getIsUnlocked();
            setStageSpeech(
                SpeakerSide::LEFT,
                "VICTOR",
                justUnlocked
                ? "New morning - and the Private Airport Hangar just opened up. Let's make it count."
                : "New day, 3 Action Points restored. Let's keep pressing Katrina.",
                justUnlocked ? StageMood::DISCOVERY : StageMood::POSITIVE,
                { "3 AP", "+20 EN" },
                { accentSapphire, accentEmerald },
                true,
                false
            );
            gStage.meterPulse[0] = 0.8f;
        }
        };

    // ================= 1. TOP COMMAND BAR =================
    DrawRectangle(0, 0, 1280, 92, panelHeader);
    DrawLine(0, 91, 1280, 91, Color{ 168, 184, 206, 175 });
    DrawLine(0, 93, 1280, 93, Color{ 68, 80, 96, 180 });
    DrawRectangleGradientV(0, 0, 1280, 90, Color{ 195, 214, 240, 18 }, Color{ 0, 0, 0, 0 });

    const std::string caseTag = "CASE #01";
    float caseBadgeW = measureTextFont(labelFont, caseTag, 11, 0.9f) + 18.0f;
    drawBadge(18.0f, 14.0f, caseTag, Color{ 190, 206, 228, 30 }, accentSilver, accentSilverBright);

    float suspectX = 18.0f + caseBadgeW + 10.0f;
    const std::string suspectName = "Katrina Petrova";
    int suspectSize = fitFontSize(displayBoldFont, suspectName, 25, 15, 0.7f, 368.0f - suspectX);
    drawTextFont(displayBoldFont, suspectName, suspectX, 12.0f + (25 - suspectSize) * 0.4f, suspectSize, 0.7f, accentSilverBright);

    std::string dayBadge = "DAY " + std::to_string(game.getCurrentDay()) + " / " + std::to_string(game.getMaxDays());
    float dayBadgeW = measureTextFont(labelFont, dayBadge, 11, 0.9f) + 18.0f;
    drawBadge(18.0f, 52.0f, dayBadge, Color{ 72, 166, 248, 38 }, accentSapphire, textLight);
    drawActionPips(18.0f + dayBadgeW + 12.0f, 54.0f, player.getActionPoints(), 3);

    // Top meters with spacing fix ("CASE GOAL 75%" no longer crowds "0%") + reaction pulse halos
    Rectangle mEn = { 384, 34, 168, 16 };
    Rectangle mCs = { 572, 34, 186, 16 };
    Rectangle mSu = { 778, 34, 168, 16 };
    if (gStage.meterPulse[0] > 0.02f) DrawRectangleRounded({ mEn.x - 4, mEn.y - 4, mEn.width + 8, mEn.height + 8 }, 0.3f, 6, Color{ 52, 208, 132, clampByte(gStage.meterPulse[0] * 110.0f) });
    if (gStage.meterPulse[1] > 0.02f) DrawRectangleRounded({ mCs.x - 4, mCs.y - 4, mCs.width + 8, mCs.height + 8 }, 0.3f, 6, Color{ 72, 166, 248, clampByte(gStage.meterPulse[1] * 125.0f) });
    if (gStage.meterPulse[2] > 0.02f) DrawRectangleRounded({ mSu.x - 4, mSu.y - 4, mSu.width + 8, mSu.height + 8 }, 0.3f, 6, Color{ 226, 68, 80, clampByte(gStage.meterPulse[2] * 125.0f) });

    drawStatMeter(mEn, "ENERGY", displayEnergy, player.getEnergy(), 100, accentEmerald, hudIcons[0]);
    drawStatMeter(mCs, "CASE GOAL 75%", displayCaseStrength, caseFile.getCaseStrength(), 100, accentSapphire, hudIcons[1], 75);
    drawStatMeter(mSu, "SUSPICION", displaySuspicion, caseFile.getSuspicion(), 100, accentRuby, hudIcons[2], -1, true);

    drawAudioToggle({ 964, 26, 40, 40 }, mousePos, controlsActive);
    if (drawButton({ 1016, 22, 106, 48 }, "ARCHIVE", Color{ 30, 36, 46, 240 }, Color{ 46, 56, 70, 255 }, mousePos, controlsActive, false)) {
        returnToArchive = true;
    }

    bool outOfAP = (player.getActionPoints() <= 0);
    bool endDayClicked = drawButton({ 1132, 22, 130, 48 }, "END DAY >>", Color{ 28, 58, 94, 250 }, Color{ 42, 84, 134, 255 }, mousePos, controlsActive, controlsActive && outOfAP);
    if (endDayClicked || (controlsActive && IsKeyPressed(KEY_SPACE))) {
        runNextDayWithFeedback();
    }

    // ================= 2. LEFT PANEL: CITY SECTORS & KEY INVENTORY =================
    drawGlassPanel({ 18, 108, 266, 540 }, panelBorder);
    drawTextFont(displayFont, "CITY SECTORS", 32, 122, 18, 1.0f, accentSilverBright);
    DrawLine(32, 150, 270, 150, panelBorder);

    const std::string lockedTxt = "LOCKED";
    const float dynamicLockBadgeW = measureTextFont(labelFont, lockedTxt, 11, 0.9f) + 18.0f + ((lockIcon.id != 0) ? 16.0f : 0.0f);

    for (int i = 0; i < static_cast<int>(locations.size()); ++i) {
        bool unlocked = locations[i]->getIsUnlocked();
        bool isCurrent = (i == locIdx);
        Rectangle btn = { 32, static_cast<float>(164 + i * 66), 238, 54 };

        bool hovered = controlsActive && unlocked && CheckCollisionPointRec(mousePos, btn);
        bool clicked = hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

        locHoverAnim[i] += ((hovered ? 1.0f : 0.0f) - locHoverAnim[i]) * std::min(1.0f, dt * 14.0f);
        float anim = locHoverAnim[i];
        Rectangle drawBtnRect = { btn.x + anim * 4.0f, btn.y, btn.width - anim * 4.0f, btn.height };

        Color fill = !unlocked ? Color{ 20, 24, 30, 225 }
            : (isCurrent ? Color{ 34, 52, 76, 240 }
        : (hovered ? Color{ 34, 42, 54, 235 } : Color{ 24, 30, 38, 220 }));
        Color border = !unlocked ? Color{ 48, 56, 68, 255 }
            : (isCurrent ? accentSilverBright
                : (hovered ? accentSapphire : Color{ 68, 80, 96, 255 }));

        DrawRectangleRounded(drawBtnRect, 0.12f, 6, fill);
        DrawRectangleRoundedLinesEx(drawBtnRect, 0.12f, 6, (isCurrent || hovered) ? 1.8f : 1.1f, border);

        if (isCurrent) {
            DrawRectangleRounded({ drawBtnRect.x + 5.0f, drawBtnRect.y + 8.0f, 4.0f, drawBtnRect.height - 16.0f }, 0.5f, 4, accentSapphire);
        }

        Texture2D locIcon = (i >= 0 && i < 4) ? locIcons[i] : Texture2D{ 0 };
        float nameX = drawBtnRect.x + 38.0f;
        if (locIcon.id != 0) {
            Color iconCol = !unlocked ? Color{ 98, 108, 122, 200 } : (isCurrent || hovered ? accentSilverBright : textLight);
            drawTextureFit(locIcon, { drawBtnRect.x + 14.0f, drawBtnRect.y + 17.0f, 20.0f, 20.0f }, iconCol);
            nameX = drawBtnRect.x + 41.0f;
        }
        else {
            std::string idxTag = "0" + std::to_string(i + 1);
            drawTextFont(labelFont, idxTag, drawBtnRect.x + 14.0f, drawBtnRect.y + 20.0f, 12, 0.5f, isCurrent ? accentSilverBright : textMuted);
        }

        float rightLimit = !unlocked ? (drawBtnRect.x + drawBtnRect.width - dynamicLockBadgeW - 10.0f) : (drawBtnRect.x + drawBtnRect.width - 10.0f);
        Font locFont = isCurrent ? bodyBoldFont : bodyFont;
        std::string locName = locations[i]->getName();
        int locSize = fitFontSize(locFont, locName, 14, 10, 0.4f, std::max(36.0f, rightLimit - nameX));
        drawTextFont(locFont, locName, nameX, drawBtnRect.y + (drawBtnRect.height - static_cast<float>(locSize)) * 0.5f, locSize, 0.4f, unlocked ? textLight : textMuted);

        if (!unlocked) {
            drawBadge(
                drawBtnRect.x + drawBtnRect.width - dynamicLockBadgeW - 8.0f,
                drawBtnRect.y + 16.0f,
                lockedTxt,
                Color{ 226, 68, 80, 36 },
                Color{ 184, 58, 70, 195 },
                Color{ 246, 152, 160, 255 },
                lockIcon
            );
        }

        if (clicked) {
            game.travelTo(i);
            hoveredActionIndex = -1;
        }
    }

    DrawLine(32, 444, 270, 444, panelBorder);
    drawTextFont(displayFont, "KEY INVENTORY", 32, 458, 18, 1.0f, accentSilverBright);

    Rectangle itemBox = { 32, 492, 238, 78 };
    DrawRectangleRounded(itemBox, 0.10f, 6, Color{ 12, 15, 20, 225 });
    Rectangle iconSlot = { itemBox.x + 10.0f, itemBox.y + 13.0f, 52.0f, 52.0f };
    DrawRectangleRounded(iconSlot, 0.14f, 4, Color{ 18, 22, 30, 240 });

    if (player.hasItem("NGO Passkey")) {
        DrawRectangleRoundedLinesEx(itemBox, 0.10f, 6, 1.5f, accentEmerald);
        DrawRectangleRoundedLinesEx(iconSlot, 0.14f, 4, 1.2f, accentEmerald);
        if (itemPasskeyTex.id != 0) {
            drawTextureFit(itemPasskeyTex, { iconSlot.x + 4.0f, iconSlot.y + 4.0f, iconSlot.width - 8.0f, iconSlot.height - 8.0f }, WHITE);
        }
        drawBadge(iconSlot.x + iconSlot.width + 8.0f, itemBox.y + 14.0f, "ACQUIRED", Color{ 52, 208, 132, 38 }, accentEmerald, textLight);
        int itemSize = fitFontSize(bodyBoldFont, "NGO Passkey", 14, 10, 0.4f, itemBox.width - 82.0f);
        drawTextFont(bodyBoldFont, "NGO Passkey", iconSlot.x + iconSlot.width + 8.0f, itemBox.y + 44.0f, itemSize, 0.4f, textLight);
    }
    else {
        DrawRectangleRoundedLinesEx(itemBox, 0.10f, 6, 1.0f, Color{ 62, 72, 86, 255 });
        DrawRectangleRoundedLinesEx(iconSlot, 0.14f, 4, 1.0f, Color{ 56, 66, 80, 200 });
        if (itemEmptySlotTex.id != 0) {
            drawTextureFit(itemEmptySlotTex, { iconSlot.x + 4.0f, iconSlot.y + 4.0f, iconSlot.width - 8.0f, iconSlot.height - 8.0f }, Color{ 165, 175, 190, 145 });
        }
        drawTextFont(labelFont, "EMPTY SLOT", iconSlot.x + iconSlot.width + 8.0f, itemBox.y + 20.0f, 10, 0.7f, Color{ 118, 128, 144, 210 });
        drawText("No special keys", iconSlot.x + iconSlot.width + 8.0f, itemBox.y + 39.0f, 12, textMuted, false);
    }

    // Compact rule reminder card so win/loss goal is always glanceable
    Rectangle tipCard = { 32, 582, 238, 48 };
    DrawRectangleRounded(tipCard, 0.14f, 6, Color{ 16, 21, 29, 215 });
    DrawRectangleRoundedLinesEx(tipCard, 0.14f, 6, 1.0f, Color{ 74, 88, 108, 175 });
    drawTextFont(labelFont, "DAY 7 WIN: 75%+ CASE", 44, 591, 9, 0.6f, accentSapphire);
    drawTextFont(labelFont, "BLOWN COVER: 100% SUSP.", 44, 608, 9, 0.6f, Color{ 242, 118, 128, 240 });

    // ================= 3. CENTER STAGE: EPISODE INTERACTIVE VIEWPORT & BUBBLES =================
    drawGlassPanel({ 300, 108, 640, 540 }, panelBorder);

    Rectangle viewport = { 314, 122, 612, 304 };
    float shakeX = 0.0f;
    float shakeY = 0.0f;
    if (gStage.shakeTimer > 0.0f) {
        shakeX = std::sin(timeSec * 62.0f) * gStage.shakePower * (gStage.shakeTimer / 0.35f);
        shakeY = std::cos(timeSec * 54.0f) * gStage.shakePower * 0.5f * (gStage.shakeTimer / 0.35f);
    }

    beginVirtualScissor(viewport);

    // 3a. Location scene backdrop with gentle Ken Burns motion + impact zoom punch
    Texture2D sceneTex = (locIdx >= 0 && locIdx < 4)
        ? ((locationBanners[locIdx].id != 0) ? locationBanners[locIdx] : locationBgs[locIdx])
        : Texture2D{ 0 };
    if (sceneTex.id != 0) {
        float texW = static_cast<float>(sceneTex.width);
        float texH = static_cast<float>(sceneTex.height);
        float zoom = 1.04f + std::sin(timeSec * 0.35f) * 0.018f + gStage.zoomPunch;
        float coverScale = std::max(viewport.width / texW, viewport.height / texH) * zoom;
        float dw = texW * coverScale;
        float dh = texH * coverScale;
        float panX = std::sin(timeSec * 0.22f) * 10.0f;
        Rectangle dst = {
            viewport.x + (viewport.width - dw) * 0.5f + panX + shakeX,
            viewport.y + (viewport.height - dh) * 0.5f + shakeY,
            dw,
            dh
        };
        DrawTexturePro(sceneTex, { 0, 0, texW, texH }, dst, { 0, 0 }, 0.0f, WHITE);
    }
    else {
        DrawRectangleRec(viewport, Color{ 16, 20, 28, 255 });
    }

    drawLocationSceneFX(viewport, locIdx);
    DrawRectangleGradientV(static_cast<int>(viewport.x), static_cast<int>(viewport.y), static_cast<int>(viewport.width), 62, Color{ 10, 13, 18, 175 }, Color{ 10, 13, 18, 0 });
    DrawRectangleGradientV(static_cast<int>(viewport.x), static_cast<int>(viewport.y + viewport.height - 95), static_cast<int>(viewport.width), 95, Color{ 10, 13, 18, 0 }, Color{ 10, 13, 18, 225 });

    // Subtle outcome edge flash inside viewport
    if (gStage.moodTimer > 0.02f) {
        Color fCol = accentSilver;
        if (gStage.mood == StageMood::RISK_ALERT) fCol = accentRuby;
        else if (gStage.mood == StageMood::DISCOVERY) fCol = accentSapphire;
        else if (gStage.mood == StageMood::POSITIVE) fCol = accentEmerald;
        else if (gStage.mood == StageMood::BLOCKED) fCol = accentAmber;
        unsigned char fa = clampByte((gStage.moodTimer / 0.9f) * 58.0f);
        DrawRectangleLinesEx(viewport, 10.0f, Color{ fCol.r, fCol.g, fCol.b, fa });
    }

    // 3b. Determine active actors (hover preview peeks who you're about to confront!)
    Texture2D rightActorTex = { 0 };
    std::string rightActorLabel;
    Color rightRim = accentSilverBright;

    if (locIdx == 1) {
        if (hoveredActionIndex == 0 || (gStage.speaker == SpeakerSide::RIGHT && gStage.speakerName == "KATRINA")) {
            rightActorTex = charKatrinaTex;
            rightActorLabel = "KATRINA";
            rightRim = accentRuby;
        }
        else {
            rightActorTex = (charReceptionistTex.id != 0) ? charReceptionistTex : charKatrinaTex;
            rightActorLabel = (charReceptionistTex.id != 0) ? "RECEPTIONIST" : "KATRINA";
            rightRim = accentSapphire;
        }
    }
    else if (locIdx == 2) {
        rightActorTex = charDockworkerTex;
        rightActorLabel = "DOCKWORKER";
        rightRim = accentAmber;
    }
    else if (locIdx == 3) {
        if (hoveredActionIndex == 0 || (gStage.speaker == SpeakerSide::RIGHT && gStage.speakerName == "KATRINA")) {
            rightActorTex = charKatrinaTex;
            rightActorLabel = "KATRINA";
            rightRim = accentRuby;
        }
        else {
            rightActorTex = (charCustomsTex.id != 0) ? charCustomsTex : charKatrinaTex;
            rightActorLabel = (charCustomsTex.id != 0) ? "CUSTOMS" : "KATRINA";
            rightRim = accentSapphire;
        }
    }
    else if (hoveredActionIndex == 2 && charKatrinaTex.id != 0) {
        rightActorTex = charKatrinaTex;
        rightActorLabel = "SUSPECT FILE";
        rightRim = accentRuby;
    }

    bool typingFinished = (gStage.speechReveal >= static_cast<float>(gStage.speechText.size()) - 0.5f);
    bool leftSpeaking = (gStage.speaker == SpeakerSide::LEFT) || (rightActorTex.id == 0 && gStage.speaker != SpeakerSide::NONE);
    bool rightSpeaking = (gStage.speaker == SpeakerSide::RIGHT && rightActorTex.id != 0);

    Color leftRim = (gStage.mood == StageMood::RISK_ALERT && leftSpeaking) ? accentRuby
        : (gStage.mood == StageMood::POSITIVE && leftSpeaking) ? accentEmerald
        : (gStage.mood == StageMood::BLOCKED && leftSpeaking) ? accentAmber
        : accentSapphire;
    if (gStage.mood == StageMood::RISK_ALERT && rightSpeaking) rightRim = accentRuby;
    else if (gStage.mood == StageMood::DISCOVERY && rightSpeaking) rightRim = accentEmerald;

    drawActorCard(
        { viewport.x + 16.0f, viewport.y + 118.0f, 122.0f, 168.0f },
        charVictorTex,
        "VICTOR",
        labelFont,
        leftRim,
        leftSpeaking,
        !typingFinished,
        true,
        gStage.leftEnter,
        gStage.mood,
        gStage.moodTimer,
        timeSec
    );

    if (rightActorTex.id != 0) {
        drawActorCard(
            { viewport.x + viewport.width - 138.0f, viewport.y + 118.0f, 122.0f, 168.0f },
            rightActorTex,
            rightActorLabel,
            labelFont,
            rightRim,
            rightSpeaking,
            !typingFinished,
            false,
            gStage.rightEnter,
            gStage.mood,
            gStage.moodTimer,
            timeSec
        );
    }

    // 3c. Anchored Episode-style speech bubble (or raw field log transcript overlay)
    if (gStage.showRawLog) {
        Rectangle logCard = { viewport.x + 32.0f, viewport.y + 62.0f, viewport.width - 64.0f, 188.0f };
        DrawRectangleRounded(logCard, 0.08f, 6, Color{ 12, 16, 23, 240 });
        drawDoubleFrame(logCard, 4.0f, accentSilverBright, Color{ 98, 114, 136, 170 });
        drawBadge(logCard.x + 14.0f, logCard.y + 12.0f, "FULL FIELD LOG", Color{ 72, 166, 248, 38 }, accentSapphire, textLight);
        drawWrappedTextFont(bodyFont, game.getLastLogMessage(), { logCard.x + 16.0f, logCard.y + 44.0f, logCard.width - 32.0f, 130.0f }, 14, 0.35f, 5.0f, textLight);
    }
    else {
        std::string shownText = gStage.speechText.substr(0, static_cast<size_t>(gStage.speechReveal));
        Color bubbleAccent = rightSpeaking ? rightRim : leftRim;
        drawSpeechBubble(
            viewport,
            rightSpeaking ? SpeakerSide::RIGHT : (leftSpeaking ? SpeakerSide::LEFT : SpeakerSide::NONE),
            gStage.speakerName,
            shownText,
            typingFinished,
            bubbleAccent,
            gStage.outcomeChips,
            gStage.outcomeColors,
            bodyFont,
            labelFont,
            timeSec
        );
    }

    // 3d. Evidence / Passkey Reveal Slam-In Exhibit Card
    if (gStage.popup.active) {
        float tPop = gStage.popup.timer;
        float popIn = easeOutBack(clamp01(tPop / 0.28f));
        float popOut = (tPop > gStage.popup.maxTimer - 0.35f) ? clamp01((gStage.popup.maxTimer - tPop) / 0.35f) : 1.0f;
        float s = popIn * (0.85f + 0.15f * popOut);
        float pw = 218.0f * s;
        float ph = 114.0f * s;
        Rectangle pc = { viewport.x + viewport.width * 0.5f - pw * 0.5f, viewport.y + 24.0f, pw, ph };
        unsigned char pa = clampByte(popOut * 248.0f);

        DrawRectangleRounded({ pc.x - 4, pc.y - 4, pc.width + 8, pc.height + 8 }, 0.12f, 6, Color{ gStage.popup.accent.r, gStage.popup.accent.g, gStage.popup.accent.b, clampByte(popOut * 90.0f) });
        DrawRectangleRounded(pc, 0.10f, 6, Color{ 18, 23, 32, pa });
        DrawRectangleRoundedLinesEx(pc, 0.10f, 6, 2.0f, Color{ gStage.popup.accent.r, gStage.popup.accent.g, gStage.popup.accent.b, pa });

        Texture2D pTex = gStage.popup.isPasskey ? itemPasskeyTex : getEvidenceIcon(gStage.popup.title);
        if (pTex.id != 0) {
            drawTextureFit(pTex, { pc.x + 12.0f, pc.y + 28.0f, 64.0f * s, 64.0f * s }, Color{ 255, 255, 255, pa });
        }
        drawTextFont(labelFont, gStage.popup.badge, pc.x + 14.0f, pc.y + 10.0f, 10, 0.8f, Color{ gStage.popup.accent.r, gStage.popup.accent.g, gStage.popup.accent.b, pa });
        drawWrappedTextFont(bodyBoldFont, gStage.popup.title, { pc.x + 84.0f * s, pc.y + 34.0f, pc.width - 96.0f * s, 68.0f * s }, 13, 0.25f, 3.0f, Color{ 242, 246, 252, pa });
    }

    // 3e. Floating stat delta chips rising smoothly
    for (const FloatingChip& fc : gStage.chips) {
        float ratio = clamp01(1.0f - fc.life / fc.maxLife);
        unsigned char a = clampByte(ratio * 255.0f);
        float w = measureTextFont(labelFont, fc.text, 11, 0.7f) + 16.0f;
        DrawRectangleRounded({ fc.x - w * 0.5f, fc.y, w, 22.0f }, 0.50f, 6, Color{ 14, 18, 26, clampByte(a * 0.88f) });
        DrawRectangleRoundedLinesEx({ fc.x - w * 0.5f, fc.y, w, 22.0f }, 0.50f, 6, 1.3f, Color{ fc.color.r, fc.color.g, fc.color.b, a });
        drawTextFont(labelFont, fc.text, fc.x - w * 0.5f + 8.0f, fc.y + 6.0f, 11, 0.7f, Color{ 245, 248, 255, a });
    }

    // 3f. Top-left location nameplate & top-right [LOG] toggle pill
    std::string locTitle = currentLoc.getName();
    float titleW = measureTextFont(displayBoldFont, locTitle, 17, 0.6f) + 26.0f;
    Rectangle locPill = { viewport.x + 12.0f, viewport.y + 10.0f, std::min(titleW, 380.0f), 30.0f };
    DrawRectangleRounded(locPill, 0.35f, 6, Color{ 12, 16, 22, 212 });
    DrawRectangleRoundedLinesEx(locPill, 0.35f, 6, 1.0f, Color{ 158, 174, 196, 185 });
    int lsz = fitFontSize(displayBoldFont, locTitle, 17, 11, 0.6f, locPill.width - 18.0f);
    drawTextFont(displayBoldFont, locTitle, locPill.x + 10.0f, locPill.y + (locPill.height - static_cast<float>(lsz)) * 0.5f, lsz, 0.6f, accentSilverBright);

    Rectangle logBtn = { viewport.x + viewport.width - 84.0f, viewport.y + 10.0f, 72.0f, 26.0f };
    if (drawButton(logBtn, gStage.showRawLog ? "HIDE" : "LOG", Color{ 18, 24, 34, 215 }, Color{ 36, 46, 62, 240 }, mousePos, controlsActive)) {
        gStage.showRawLog = !gStage.showRawLog;
    }

    // Click inside viewport to skip typewriter or dismiss popup immediately
    if (controlsActive && CheckCollisionPointRec(mousePos, viewport) && !CheckCollisionPointRec(mousePos, logBtn) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        if (gStage.popup.active) gStage.popup.active = false;
        if (!typingFinished) gStage.speechReveal = static_cast<float>(gStage.speechText.size());
    }

    EndScissorMode();
    drawDoubleFrame(viewport, 4.0f, Color{ 170, 184, 204, 220 }, Color{ 98, 112, 130, 150 });

    // 3g. Episode-style Rounded Conversational Choice Bubbles (3 actions + 1 smart contextual bubble)
    drawTextFont(labelFont, "CHOOSE YOUR NEXT MOVE", 318, 435, 10, 0.9f, textMuted);
    std::string apBadgeTxt = outOfAP ? "OUT OF AP - END DAY" : (std::to_string(player.getActionPoints()) + " AP LEFT");
    float apBW = measureTextFont(labelFont, apBadgeTxt, 11, 0.9f) + 18.0f;
    drawBadge(926.0f - apBW, 431.0f, apBadgeTxt, outOfAP ? Color{ 238, 190, 92, 42 } : Color{ 72, 166, 248, 30 }, outOfAP ? accentAmber : accentSapphire, outOfAP ? accentAmber : accentSilverBright);

    hoveredActionIndex = -1;
    for (int choice = 1; choice <= 3; ++choice) {
        std::string line, tag;
        Color col;
        int iconIdx = 0;
        bool isDone = false;
        getEpisodeChoiceData(locIdx, choice, player, caseFile, line, tag, col, iconIdx, isDone);

        bool keyHit = controlsActive && (
            (choice == 1 && IsKeyPressed(KEY_ONE)) ||
            (choice == 2 && IsKeyPressed(KEY_TWO)) ||
            (choice == 3 && IsKeyPressed(KEY_THREE))
            );
        bool cardHovered = false;
        Texture2D actIcon = (iconIdx >= 0 && iconIdx < 5) ? actIcons[iconIdx] : Texture2D{ 0 };
        bool clicked = drawEpisodeChoiceBubble(
            { 314.0f, static_cast<float>(456 + (choice - 1) * 44), 612.0f, 38.0f },
            choice - 1,
            std::to_string(choice),
            line,
            tag,
            col,
            actIcon,
            mousePos,
            controlsActive,
            false,
            false,
            isDone,
            dt,
            bodyFont,
            bodyBoldFont,
            labelFont,
            cardHovered
        );
        if (cardHovered) hoveredActionIndex = choice - 1;
        if (clicked || keyHit) {
            runActionWithFeedback(choice);
        }
    }

    // Smart contextual 4th bubble (keeps every option actionable with zero changes to Game.cpp)
    int b4Action = 0; // 0 = toggle log, 1 = nextDay, 2 = travel(loc)
    int b4TargetLoc = 0;
    std::string b4Line = gStage.showRawLog ? "Hide raw field log transcript" : "Read the full field log transcript";
    std::string b4Tag = gStage.showRawLog ? "CLOSE LOG" : "REPORT";
    Color b4Col = accentSilver;
    bool b4Pulse = false;

    if (outOfAP) {
        b4Action = 1;
        b4Line = (game.getCurrentDay() >= game.getMaxDays()) ? "Face the Day 7 Verdict >>" : ("Wrap up tonight - advance to Day " + std::to_string(game.getCurrentDay() + 1) + " >>");
        b4Tag = "END DAY";
        b4Col = accentAmber;
        b4Pulse = true;
    }
    else if (locIdx == 0 && caseFile.getEvidenceCount() == 0) {
        b4Action = 2; b4TargetLoc = 1;
        b4Line = "Head straight to NGO HQ to start digging";
        b4Tag = "TRAVEL ->";
        b4Col = accentSapphire;
    }
    else if (locIdx == 1 && player.hasItem("NGO Passkey") && !hasEvidenceTitle(caseFile, "Smuggled Contraband Manifest")) {
        b4Action = 2; b4TargetLoc = 2;
        b4Line = "Take the passkey to Pier 9 Docks";
        b4Tag = "TRAVEL ->";
        b4Col = accentAmber;
    }
    else if (locIdx == 2 && locations[3]->getIsUnlocked() && !hasEvidenceTitle(caseFile, "Katrina's Private Hangar Manifest")) {
        b4Action = 2; b4TargetLoc = 3;
        b4Line = "Move on to the Private Airport Hangar";
        b4Tag = "TRAVEL ->";
        b4Col = accentSapphire;
    }
    else if (locIdx != 0 && player.getEnergy() < 20) {
        b4Action = 2; b4TargetLoc = 0;
        b4Line = "Fall back to the Safehouse to recharge";
        b4Tag = "REST ->";
        b4Col = accentEmerald;
    }

    bool b4Hovered = false;
    bool b4Clicked = drawEpisodeChoiceBubble(
        { 314.0f, 592.0f, 612.0f, 38.0f },
        3,
        (b4Action == 1) ? ">>" : ((b4Action == 2) ? "->" : "i"),
        b4Line,
        b4Tag,
        b4Col,
        (b4Action == 2) ? locIcons[b4TargetLoc] : Texture2D{ 0 },
        mousePos,
        controlsActive,
        true,
        b4Pulse,
        false,
        dt,
        bodyFont,
        bodyBoldFont,
        labelFont,
        b4Hovered
    );
    if (b4Clicked) {
        if (b4Action == 1) runNextDayWithFeedback();
        else if (b4Action == 2) game.travelTo(b4TargetLoc);
        else gStage.showRawLog = !gStage.showRawLog;
    }

    // ================= 4. RIGHT PANEL: PINNED CLUE BOARD / SCROLLABLE DOSSIER =================
    drawGlassPanel({ 956, 108, 306, 540 }, panelBorder);
    drawTextFont(displayFont, "CASE DOSSIER", 970, 122, 18, 1.0f, accentSilverBright);

    std::string evBadge = std::to_string(caseFile.getEvidenceCount()) + " / 6 CLUES";
    float evBadgeW = measureTextFont(labelFont, evBadge, 11, 0.9f) + 18.0f;
    drawBadge(1248.0f - evBadgeW, 121.0f, evBadge, Color{ 72, 166, 248, 38 }, accentSapphire, textLight);
    DrawLine(970, 152, 1248, 152, panelBorder);

    int strength = caseFile.getCaseStrength();
    bool readyToArrest = (strength >= 75);
    Rectangle statusCard = { 970, 164, 278, 42 };
    DrawRectangleRounded(statusCard, 0.12f, 6, readyToArrest ? Color{ 52, 208, 132, 36 } : Color{ 72, 166, 248, 28 });
    DrawRectangleRoundedLinesEx(statusCard, 0.12f, 6, 1.3f, readyToArrest ? accentEmerald : accentSapphire);

    std::string statusText = (strength >= 100) ? "STATUS: AIRTIGHT CASE (100%)"
        : (readyToArrest ? "WARRANT READY (WIN ON DAY 7)" : "STATUS: GATHERING EVIDENCE");
    int stFontSize = fitFontSize(labelFont, statusText, 10, 8, 0.6f, statusCard.width - 20.0f);
    float stW = measureTextFont(labelFont, statusText, stFontSize, 0.6f);
    drawTextFont(
        labelFont,
        statusText,
        statusCard.x + (statusCard.width - stW) * 0.5f,
        statusCard.y + (statusCard.height - static_cast<float>(stFontSize)) * 0.5f,
        stFontSize,
        0.6f,
        readyToArrest ? accentEmerald : accentSilverBright
    );

    Rectangle dossierArea = { 970, 218, 278, 412 };
    DrawRectangleRounded(dossierArea, 0.03f, 6, Color{ 11, 14, 19, 220 });
    DrawRectangleRoundedLinesEx(dossierArea, 0.03f, 6, 1.0f, Color{ 68, 80, 96, 220 });
    drawScrollableDossier(caseFile, dossierArea, mousePos, controlsActive);

    // ================= 5. FOOTER =================
    const std::string footText = "CONTROLS: [1-3] ACT  |  [CLICK BUBBLE] SKIP / LOG  |  [SPACE] END DAY  |  [WHEEL] SCROLL DOSSIER  |  [F11] FULLSCREEN";
    int fSize = fitFontSize(labelFont, footText, 10, 8, 0.6f, 1236.0f);
    drawTextFont(labelFont, footText, 22.0f, 668.0f, fSize, 0.6f, textMuted);

    // ================= 6. DAY TRANSITION BANNER =================
    if (isPlaying && dayBannerTimer > 0.0f) {
        float alphaRatio = std::min(1.0f, dayBannerTimer * 2.0f);
        unsigned char bannerAlpha = clampByte(alphaRatio * 240.0f);
        Rectangle banner = { 475, 12, 330, 36 };
        DrawRectangleRounded(banner, 0.16f, 6, Color{ 16, 20, 28, bannerAlpha });
        DrawRectangleRoundedLinesEx(banner, 0.16f, 6, 1.5f, Color{ 226, 234, 244, bannerAlpha });

        std::string dayMsg = "DAY " + std::to_string(game.getCurrentDay()) + " OF " + std::to_string(game.getMaxDays()) + "  |  3 AP RESTORED";
        int dmSize = fitFontSize(labelFont, dayMsg, 12, 9, 0.8f, banner.width - 20.0f);
        float msgW = measureTextFont(labelFont, dayMsg, dmSize, 0.8f);
        drawTextFont(labelFont, dayMsg, banner.x + (banner.width - msgW) * 0.5f, banner.y + (banner.height - static_cast<float>(dmSize)) * 0.5f, dmSize, 0.8f, Color{ 226, 234, 244, bannerAlpha });
    }

    // ================= 7. VERDICT OVERLAY =================
    if (!isPlaying) {
        DrawRectangle(0, 0, 1280, 720, Color{ 8, 10, 14, 224 });

        Rectangle modal = { 300, 180, 680, 360 };
        bool won = (currentState == GameState::WON);
        Color themeColor = won ? accentEmerald : accentRuby;

        drawGlassPanel(modal, themeColor, true);
        drawDoubleFrame({ modal.x + 8.0f, modal.y + 8.0f, modal.width - 16.0f, modal.height - 16.0f }, 5.0f, themeColor, Color{ themeColor.r, themeColor.g, themeColor.b, 120 });

        if (bureauEmblemTex.id != 0) {
            drawTextureFit(bureauEmblemTex, { 334.0f, 204.0f, 34.0f, 34.0f }, Color{ 240, 245, 255, 230 });
        }
        drawBadge(
            (bureauEmblemTex.id != 0) ? 376.0f : 334.0f,
            210.0f,
            won ? "OPERATION SUCCESSFUL" : "OPERATION COMPROMISED",
            Color{ themeColor.r, themeColor.g, themeColor.b, 38 },
            themeColor,
            textLight
        );

        Rectangle mugshotFrame = { 828.0f, 212.0f, 118.0f, 148.0f };
        Texture2D suspectTex = (charKatrinaTex.id != 0) ? charKatrinaTex : katrinaThumb;
        if (suspectTex.id != 0) {
            drawPortraitInset(mugshotFrame, suspectTex, won ? "APPREHENDED" : "AT LARGE", themeColor);
        }

        drawStampImageOrFallback(
            won ? stampArrestedTex : stampFailedTex,
            { (suspectTex.id != 0) ? 878.0f : 860.0f, 384.0f },
            152.0f,
            58.0f,
            -10.0f,
            won ? "ARRESTED" : "FAILED",
            themeColor,
            Color{ 255, 255, 255, 240 }
        );

        const float textLeft = 334.0f;
        const float textMaxW = (suspectTex.id != 0) ? 470.0f : 610.0f;

        std::string headline = won ? "Case Closed - Katrina Arrested" : "Investigation Failed";
        int hlSize = fitFontSize(displayBoldFont, headline, 29, 17, 0.7f, textMaxW);
        drawTextFont(displayBoldFont, headline, textLeft, 250.0f, hlSize, 0.7f, themeColor);

        drawWrappedTextFont(bodyFont, game.getLastLogMessage(), { textLeft, 298.0f, textMaxW, 134.0f }, 16, 0.4f, 6.0f, textLight);

        if (won && waxSealTex.id != 0) {
            drawTextureFit(waxSealTex, { 614.0f, 463.0f, 52.0f, 52.0f }, Color{ 255, 248, 232, 245 });
        }

        bool modalActive = (inputLockTimer <= 0.0f);
        if (drawButton({ 334, 464, 260, 50 }, "PLAY AGAIN", Color{ 34, 42, 54, 255 }, Color{ 52, 64, 80, 255 }, mousePos, modalActive)) {
            game.resetGame();
            resetTransientVisuals();
        }
        if (drawButton({ 686, 464, 260, 50 }, "CASE ARCHIVE", accentRubyDeep, Color{ 162, 42, 60, 255 }, mousePos, modalActive)) {
            returnToArchive = true;
        }
    }

    if (screenFadeAlpha > 0.01f) {
        DrawRectangle(0, 0, 1280, 720, Color{ 10, 12, 16, clampByte(screenFadeAlpha * 255.0f) });
    }

    if (returnToArchive) {
        game.returnToCaseSelect();
        resetTransientVisuals();
    }
}