#pragma once
#include <string>
#include <vector>
#include "raylib.h"
#include "Game.h"

class UI {
private:
    Game& game;

    // Recursive file discovery index for case-insensitive, subfolder & double-extension loading
    std::vector<std::string> projectFiles;

    // Typography hierarchy (sleek noir serif + sans + cursive hero)
    Font bodyFont;
    Font bodyBoldFont;
    Font displayFont;
    Font displayBoldFont;
    Font labelFont;
    Font titleCursiveFont;
    bool ownsBodyFont;
    bool ownsBodyBoldFont;
    bool ownsDisplayFont;
    bool ownsDisplayBoldFont;
    bool ownsLabelFont;
    bool ownsTitleCursiveFont;
    int titleCursiveSize;
    float titleCursiveSpacing;
    float titleCursiveY;

    // Core backdrops, archive & framing textures (checklist + extras)
    Texture2D katrinaThumb;
    Texture2D locationBgs[4];
    Texture2D locationBanners[4];      // optional 1028x216 uncropped center strips
    Texture2D archiveBg;
    Texture2D vignetteTex;             // overlay_vignette.png (transparent black edge vignette)
    Texture2D lockedCaseThumbs[2];
    Texture2D fxFogTex;                // fx_fog.png or procedural seamless looping mist
    Texture2D folderGrainTex;          // folder_tex.png or procedural cool slate fiber grain

    // Animated FX sprite sheets (optional horizontal strips)
    Texture2D fxCandleSheet;
    Texture2D fxSteamSheet;
    Texture2D fxBeaconSheet;
    Texture2D fxRadarSheet;

    // Diagnostic reasons if a primary texture fails to load/decode
    std::string locFailReasons[4];
    std::string caseFailReasons[2];
    std::string katrinaFailReason;

    // HUD, navigation, action & audio icons (64x64 white PNGs)
    Texture2D hudIcons[3];             // 0: energy, 1: case, 2: suspicion
    Texture2D apIcons[2];              // 0: full, 1: empty
    Texture2D locIcons[4];             // 0: safehouse, 1: ngo, 2: docks, 3: airport
    Texture2D lockIcon;
    Texture2D actIcons[5];             // 0: rest, 1: analyze, 2: stealth, 3: infiltrate, 4: question
    Texture2D audioIcons[2];           // 0: on, 1: off

    // Character portraits (Rebekah's asset pack)
    Texture2D charVictorTex;
    Texture2D charKatrinaTex;
    Texture2D charReceptionistTex;
    Texture2D charDockworkerTex;
    Texture2D charCustomsTex;

    // Evidence thumbnails (Rebekah's asset pack)
    Texture2D evLedgerTex;
    Texture2D evFolderTex;
    Texture2D evManifestTex;
    Texture2D evRecordingTex;
    Texture2D evPhotographTex;
    Texture2D evFingerprintTex;

    // Inventory, branding & stamp textures (Rebekah's asset pack)
    Texture2D itemPasskeyTex;
    Texture2D itemEmptySlotTex;
    Texture2D stampArrestedTex;
    Texture2D stampClassifiedTex;
    Texture2D stampFailedTex;
    Texture2D waxSealTex;
    Texture2D bureauEmblemTex;

    // Color palette (Cool Smoked-Obsidian, Brushed Silver + Jewel-Tone Accents)
    Color bgDark;
    Color panelBg;
    Color panelHeader;
    Color panelBorder;
    Color accentSilver;
    Color accentSilverBright;
    Color accentRuby;
    Color accentRubyDeep;
    Color accentEmerald;
    Color accentSapphire;
    Color accentAmber;
    Color textLight;
    Color textMuted;

    // Smooth animation, scrolling & UI state
    float locHoverAnim[4];
    float actionHoverAnim[3];
    float caseHoverAnim;
    int hoveredActionIndex;
    float displayEnergy;
    float displayCaseStrength;
    float displaySuspicion;
    float screenFadeAlpha;
    float inputLockTimer;
    float dayBannerTimer;
    float dossierScrollY;
    int lastDaySeen;
    GameState lastScreenState;
    std::string cachedLog;
    float logRevealChars;
    bool audioMuted;

    // File indexing & smart texture loading
    void indexProjectFiles();
    std::string findTexturePath(const std::string& baseName) const;
    std::string detectFormatName(const unsigned char* data, int dataSize) const;
    Image loadImageSmart(const std::string& baseName, std::string* outReason = nullptr) const;
    Texture2D loadOptionalTexture(const std::string& baseName, std::string* outReason = nullptr) const;
    Texture2D loadAlphaAsset(const std::string& baseName) const;
    Texture2D loadIconTexture(const std::string& baseName, bool forceMonochromeWhite) const;
    Texture2D loadTopFogTexture(const std::string& baseName) const;
    Texture2D generateSeamlessFogTexture() const;
    Texture2D generateFolderGrainTexture() const;
    void unloadTex(Texture2D& tex);

    // Low-level drawing & typography helpers
    void drawTextureCover(Texture2D tex, Rectangle bounds, Color tint) const;
    void drawTextureCoverTop(Texture2D tex, Rectangle bounds, float yBias, Color tint) const;
    void drawTextureFit(Texture2D tex, Rectangle bounds, Color tint) const;
    void drawSpriteFrame(Texture2D sheet, int defaultFrames, float fps, Rectangle dst, Color tint) const;
    void drawTextFont(Font font, const std::string& text, float x, float y, int fontSize, float spacing, Color color) const;
    void drawText(const std::string& text, float x, float y, int fontSize, Color color, bool bold = false) const;
    float measureTextFont(Font font, const std::string& text, int fontSize, float spacing) const;
    float measureText(const std::string& text, int fontSize, bool bold = false) const;
    void drawRotatedRectLines(Vector2 center, float w, float h, float rotDeg, float thick, Color color) const;
    void drawDoubleFrame(Rectangle bounds, float inset, Color outerCol, Color innerCol) const;
    void drawGlassPanel(Rectangle bounds, Color borderColor, bool highlightTop = true) const;
    void drawBadge(float x, float y, const std::string& text, Color bgCol, Color borderCol, Color txtCol, Texture2D icon = { 0 }) const;

    // Physical Dossier components (Archive Screen)
    void drawTapeStrip(Vector2 center, float w, float h, float rotDeg) const;
    void drawSilverPin(Vector2 pos) const;
    void drawRubberStamp(Vector2 center, float w, float h, float rotDeg, const std::string& text, Color inkColor) const;
    void drawStampImageOrFallback(Texture2D stampTex, Vector2 center, float w, float h, float rotDeg, const std::string& fallbackText, Color inkColor, Color tint) const;
    void drawDossierCard(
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
    );

    // Atmosphere & Scene FX
    void drawVignette() const;
    void drawFogLayer(Rectangle bounds, float speed, float alphaScale, Color tint) const;
    void drawAtmosphere(int locationIndex, bool inCasePlay) const;
    void drawLocationSceneFX(Rectangle bounds, int locationIndex) const;
    void drawPortraitInset(Rectangle frame, Texture2D portrait, const std::string& caption, Color accentCol) const;
    void getActivePortrait(int locationIndex, int hoveredAction, Texture2D& outTex, std::string& outCaption) const;

    // Interactive controls & HUD components
    bool drawButton(Rectangle bounds, const std::string& label, Color baseColor, Color hoverColor, Vector2 mousePos, bool enabled = true, bool pulseHighlight = false, Texture2D leftIcon = { 0 });
    bool drawAudioToggle(Rectangle bounds, Vector2 mousePos, bool enabled);
    bool drawActionCard(Rectangle bounds, int index, const std::string& title, const std::string& tag, Color tagColor, Texture2D icon, Vector2 mousePos, bool enabled, float dt, bool& outHovered);
    void drawStatMeter(Rectangle bounds, const std::string& label, float smoothVal, int targetVal, int maxVal, Color fillColor, Texture2D icon = { 0 }, int goalMark = -1, bool dangerPulse = false) const;
    void drawActionPips(float x, float y, int currentAP, int maxAP) const;

    // Safe text wrapping & scrollable evidence dossier
    std::vector<std::string> wrapTextLines(Font font, const std::string& text, float maxWidth, int fontSize, float spacing) const;
    void drawWrappedTextFont(Font font, const std::string& text, Rectangle bounds, int fontSize, float spacing, float lineGap, Color color) const;
    void drawWrappedText(const std::string& text, Rectangle bounds, int fontSize, Color color) const;
    Texture2D getEvidenceIcon(const std::string& title) const;
    void drawScrollableDossier(const CaseFile& caseFile, Rectangle bounds, Vector2 mousePos, bool allowScroll);

    // Scene & screen renderers
    void drawLocationScene(Rectangle bounds, int locationIndex, int hoveredAction) const;
    void drawCaseSelectScreen(Vector2 mousePos, float dt);
    void getActionDetails(int locationIndex, int choice, std::string& outTitle, std::string& outTag, Color& outTagColor, int& outIconIndex) const;
    void resetTransientVisuals();

public:
    explicit UI(Game& gameRef);
    ~UI();

    void updateAndDraw(Vector2 mousePos);
};
