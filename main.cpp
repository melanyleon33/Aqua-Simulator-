#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include "raylib.h"
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <algorithm>

enum class FishType { CLOWNFISH, ANGELFISH, PUFFER, SEAHORSE, GOLDFISH };
enum class CastleColor { PINK_ROYAL, AQUA_PEARL, CORAL_SUNSET, LAVENDER_MIST };
enum class SugarAccessory { NONE, FORK, WAND, HAT };

struct Particle {
    Vector2 pos;
    float vy;
    float vx;
    float radius;
    float alpha;
    float phase;
    int kind;
    Color color;
};

struct Fish {
    Vector2 pos;
    Vector2 vel;
    Vector2 target;
    float heading;
    float phase;
    float size;
    float aiTimer;
    FishType type;
    std::string name;
    SugarAccessory acc = SugarAccessory::NONE;
    std::string speech = "";
    float speechTimer = 0.0f;
};

struct FoodPellet {
    Vector2 pos;
    float vy;
    bool active;
};

struct FloatingPopup {
    Vector2 pos;
    float vy;
    float life;
    Color color;
    std::string text;
};

struct OutsideProp {
    int kind;
    Vector2 pos;
    Color color;
    float scale;
};

struct CastleFurniture {
    int kind;
    Vector2 pos;
    bool openOrActive;
};

struct Mermaid {
    std::string name;
    Vector2 pos;
    Vector2 vel;
    Vector2 target;
    float heading;
    float phase;
    float aiTimer;
    float scale;
    float doubleClickWindow;
    bool isPinkHair;
    bool hasWand;
    bool inCastle = false;
    int tiaraStyle;
    Color hairColor;
    Color tailColor;
    Color bikiniColor;
    std::string speech;
    float speechTimer;
};

struct CrabBoss {
    bool active = false;
    Vector2 pos = { 120.0f, 595.0f };
    float vx = 1.6f;
    float flash = 0.0f;
    float respawnTimer = 0.0f;
    int hp = 3;
    int maxHp = 3;
};

struct SharkEnemy {
    bool active = false;
    Vector2 pos = { -80.0f, 300.0f };
    Vector2 vel = { 2.1f, 0.3f };
    Vector2 steerTarget = { 650.0f, 320.0f };
    float heading = 0.0f;
    float phase = 0.0f;
    float flash = 0.0f;
    float steerTimer = 2.0f;
    float respawnTimer = 0.0f;
    int hp = 10;
    int maxHp = 10;
};

struct GameState {
    int screenWidth = 1080;
    int screenHeight = 720;
    bool onEntryScreen = true;
    bool insideCastle = false;
    bool shopOpen = false;
    bool ownsPinkCastle = false;

    int coins = 120;
    int totalCoinsEarned = 0;
    int xp = 0;
    int level = 1;
    int nextLevelCoins = 200;
    int feedingsCount = 0;
    int nextFishSpeciesIdx = 1;
    int nextMermaidUnlockIdx = 0;

    int pendingOutsideProp = -1;
    int pendingFurniture = -1;
    Color pendingRockColor = GRAY;
    CastleColor castleColor = CastleColor::PINK_ROYAL;
    bool hasCastleExterior = false;
    Vector2 castlePos = { 820.0f, 575.0f };

    int draggedMermaidIdx = -1;
    Vector2 dragOffset = { 0.0f, 0.0f };
    int selectedMermaidIdx = 0;
    bool hasWandUnlocked = false;
    int unlockedTiara = 0;

    std::string bookshelfItemFound = "";
    float bookshelfBannerTimer = 0.0f;
};

static float LerpAngle(float a, float b, float t) {
    float diff = fmodf(b - a + PI, 2.0f * PI) - PI;
    if (diff < -PI) diff += 2.0f * PI;
    return a + diff * t;
}

static float SandHeightAt(float x, int width) {
    float norm = x / (float)width;
    float hill1 = sinf(norm * PI * 3.0f) * 16.0f;
    float hill2 = cosf(norm * PI * 7.0f + 0.6f) * 7.0f;
    return 608.0f + hill1 + hill2;
}

static Vector2 RandomAquariumSpot(int width) {
    float x = 90.0f + (float)(rand() % std::max(100, width - 180));
    float maxY = SandHeightAt(x, width) - 34.0f;
    float y = 125.0f + (float)(rand() % std::max(80, (int)(maxY - 125.0f)));
    return { x, y };
}

static Vector2 RandomCastleSpot() {
    float x = 250.0f + (float)(rand() % 580);
    float y = 260.0f + (float)(rand() % 220);
    return { x, y };
}

static void SpawnPopup(std::vector<FloatingPopup>& popups, Vector2 pos, const std::string& text, Color color) {
    popups.push_back({ pos, -34.0f, 1.45f, color, text });
}

static void AddCoins(GameState& gs, std::vector<FloatingPopup>& popups, int amount, Vector2 popupPos, const std::string& label = "") {
    gs.coins += amount;
    gs.totalCoinsEarned += amount;
    std::string msg = label.empty() ? ("+$" + std::to_string(amount)) : (label + " +$" + std::to_string(amount));
    SpawnPopup(popups, popupPos, msg, GOLD);
}

static void AddXP(GameState& gs, std::vector<FloatingPopup>& popups, int amount, Vector2 popupPos) {
    gs.xp += amount;
    SpawnPopup(popups, popupPos, "+" + std::to_string(amount) + " XP", SKYBLUE);
}

static void DrawSparkleStar(Vector2 c, float r, Color col) {
    DrawLineEx({ c.x - r, c.y }, { c.x + r, c.y }, 2.0f, col);
    DrawLineEx({ c.x, c.y - r }, { c.x, c.y + r }, 2.0f, col);
    DrawLineEx({ c.x - r * 0.6f, c.y - r * 0.6f }, { c.x + r * 0.6f, c.y + r * 0.6f }, 1.4f, WHITE);
    DrawLineEx({ c.x - r * 0.6f, c.y + r * 0.6f }, { c.x + r * 0.6f, c.y - r * 0.6f }, 1.4f, WHITE);
}

static void DrawHeartShape(Vector2 c, float s, Color col) {
    DrawCircle((int)(c.x - s * 0.45f), (int)(c.y - s * 0.25f), s * 0.52f, col);
    DrawCircle((int)(c.x + s * 0.45f), (int)(c.y - s * 0.25f), s * 0.52f, col);
    DrawTriangle(
        { c.x - s * 0.96f, c.y - s * 0.1f },
        { c.x + s * 0.96f, c.y - s * 0.1f },
        { c.x, c.y + s * 1.05f },
        col
    );
}

static void DrawTiara(Vector2 headTop, float s, int style, float now) {
    if (style <= 0) return;
    Color rim = (style == 1) ? Color{ 255, 110, 185, 255 } : (style == 2) ? Color{ 80, 230, 255, 255 } : GOLD;
    Color gem = (style == 1) ? Color{ 160, 245, 255, 255 } : (style == 2) ? PINK : RED;
    DrawEllipse((int)headTop.x, (int)(headTop.y + 4.0f * s), 20.0f * s, 4.5f * s, rim);
    DrawTriangle({ headTop.x - 17.0f * s, headTop.y + 3.0f * s }, { headTop.x - 11.0f * s, headTop.y - 13.0f * s }, { headTop.x - 5.0f * s, headTop.y + 3.0f * s }, rim);
    DrawTriangle({ headTop.x + 5.0f * s, headTop.y + 3.0f * s }, { headTop.x + 11.0f * s, headTop.y - 13.0f * s }, { headTop.x + 17.0f * s, headTop.y + 3.0f * s }, rim);
    DrawTriangle({ headTop.x - 9.0f * s, headTop.y + 3.0f * s }, { headTop.x, headTop.y - 21.0f * s }, { headTop.x + 9.0f * s, headTop.y + 3.0f * s }, gem);
    DrawCircle((int)headTop.x, (int)(headTop.y - 7.0f * s), 3.6f * s, WHITE);
    float pulse = 3.0f + (sinf(now * 8.0f) + 1.0f) * 2.2f;
    DrawSparkleStar({ headTop.x + 16.0f * s, headTop.y - 16.0f * s }, pulse * s, WHITE);
}

static void DrawMermaid(const Mermaid& m, float now, bool isDragged, bool isSelected) {
    float s = m.scale;
    float bob = isDragged ? 0.0f : sinf(now * 2.6f + m.phase) * 6.0f * s;
    float tailWag = sinf(now * 4.2f + m.phase) * 9.0f * s;
    Vector2 p = { m.pos.x, m.pos.y + bob };

    if (isDragged || isSelected) {
        DrawCircleLines((int)p.x, (int)(p.y + 12.0f * s), 64.0f * s, isDragged ? LIME : YELLOW);
    }

    for (int b = 0; b < 5; b++) {
        float ang = now * 1.9f + m.phase + b * (2.0f * PI / 5.0f);
        float radX = 50.0f * s + sinf(now * 3.0f + b) * 5.0f * s;
        float radY = 62.0f * s;
        Vector2 bp = { p.x + cosf(ang) * radX, p.y + 10.0f * s + sinf(ang) * radY };
        float br = (3.0f + (b % 3) * 1.1f) * s;
        DrawCircle((int)bp.x, (int)bp.y, br, Fade({ 170, 240, 255, 255 }, 0.35f));
        DrawCircleLines((int)bp.x, (int)bp.y, br, Fade(WHITE, 0.85f));
    }

    if (m.isPinkHair) {
        DrawRectangleRounded({ p.x - 24.0f * s, p.y - 41.0f * s, 48.0f * s, 90.0f * s }, 0.35f, 8, m.hairColor);
        DrawLineEx({ p.x - 13.0f * s, p.y - 33.0f * s }, { p.x - 15.0f * s, p.y + 42.0f * s }, 2.0f * s, Fade(WHITE, 0.25f));
        DrawLineEx({ p.x + 13.0f * s, p.y - 33.0f * s }, { p.x + 15.0f * s, p.y + 42.0f * s }, 2.0f * s, Fade(WHITE, 0.25f));
    } else {
        for (int c = 0; c < 6; c++) {
            float cy = p.y - 33.0f * s + c * 13.0f * s;
            float cxOff = sinf((float)c * 1.4f + now * 2.0f) * 3.2f * s;
            DrawCircle((int)(p.x - 19.0f * s + cxOff), (int)cy, 11.0f * s, m.hairColor);
            DrawCircle((int)(p.x + 19.0f * s - cxOff), (int)cy, 11.0f * s, m.hairColor);
        }
    }

    Color tailShade = {
        (unsigned char)(m.tailColor.r * 0.78f),
        (unsigned char)(m.tailColor.g * 0.78f),
        (unsigned char)(m.tailColor.b * 0.78f),
        255
    };
    Color tailHi = {
        (unsigned char)std::min(255, (int)(m.tailColor.r * 1.15f)),
        (unsigned char)std::min(255, (int)(m.tailColor.g * 1.15f)),
        (unsigned char)std::min(255, (int)(m.tailColor.b * 1.15f)),
        255
    };

    float topY = p.y + 14.0f * s;
    float midY = p.y + 56.0f * s;
    float botY = p.y + 98.0f * s;

    Vector2 topL = { p.x - 17.5f * s, topY };
    Vector2 topR = { p.x + 17.5f * s, topY };
    Vector2 midL = { p.x - 14.5f * s + tailWag * 0.35f, midY };
    Vector2 midR = { p.x + 14.5f * s + tailWag * 0.35f, midY };
    Vector2 botL = { p.x - 10.5f * s + tailWag * 0.75f, botY };
    Vector2 botR = { p.x + 10.5f * s + tailWag * 0.75f, botY };

    DrawTriangle(topL, topR, midR, m.tailColor);
    DrawTriangle(topL, midR, midL, m.tailColor);
    DrawTriangle(midL, midR, botR, tailShade);
    DrawTriangle(midL, botR, botL, tailShade);

    DrawEllipse((int)(p.x + tailWag * 0.15f), (int)(p.y + 34.0f * s), 16.5f * s, 21.0f * s, m.tailColor);
    DrawEllipse((int)(p.x + tailWag * 0.50f), (int)(p.y + 72.0f * s), 13.0f * s, 22.0f * s, tailShade);

    DrawLineEx(
        { p.x, p.y + 16.0f * s },
        { p.x + tailWag * 0.75f, botY },
        2.5f * s,
        Fade(tailHi, 0.45f)
    );

    Vector2 finBase = { (botL.x + botR.x) * 0.5f, botY };
    DrawTriangle(
        finBase,
        { finBase.x - 32.0f * s, finBase.y + 24.0f * s + tailWag * 0.25f },
        { finBase.x - 10.0f * s, finBase.y + 28.0f * s + tailWag * 0.25f },
        m.tailColor
    );
    DrawTriangle(
        finBase,
        { finBase.x - 10.0f * s, finBase.y + 28.0f * s + tailWag * 0.25f },
        { finBase.x, finBase.y + 14.0f * s },
        tailShade
    );
    DrawTriangle(
        finBase,
        { finBase.x + 32.0f * s, finBase.y + 24.0f * s + tailWag * 0.25f },
        { finBase.x + 10.0f * s, finBase.y + 28.0f * s + tailWag * 0.25f },
        m.tailColor
    );
    DrawTriangle(
        finBase,
        { finBase.x + 10.0f * s, finBase.y + 28.0f * s + tailWag * 0.25f },
        { finBase.x, finBase.y + 14.0f * s },
        tailShade
    );

    Color skin = { 255, 224, 202, 255 };
    DrawEllipse((int)p.x, (int)(p.y + 3.5f * s), 12.0f * s, 18.0f * s, skin);

    Color cupShade = {
        (unsigned char)(m.bikiniColor.r * 0.72f),
        (unsigned char)(m.bikiniColor.g * 0.72f),
        (unsigned char)(m.bikiniColor.b * 0.72f),
        255
    };
    Vector2 leftCup  = { p.x - 6.0f * s, p.y + 0.5f * s };
    Vector2 rightCup = { p.x + 6.0f * s, p.y + 0.5f * s };
    DrawLineEx({ leftCup.x, leftCup.y - 2.2f * s }, { p.x - 6.4f * s, p.y - 13.5f * s }, 2.1f * s, m.bikiniColor);
    DrawLineEx({ rightCup.x, rightCup.y - 2.2f * s }, { p.x + 6.4f * s, p.y - 13.5f * s }, 2.1f * s, m.bikiniColor);
    DrawCircle((int)leftCup.x, (int)leftCup.y, 5.5f * s, cupShade);
    DrawCircle((int)(leftCup.x - 0.7f * s), (int)(leftCup.y - 1.0f * s), 4.3f * s, m.bikiniColor);
    DrawCircle((int)rightCup.x, (int)rightCup.y, 5.5f * s, cupShade);
    DrawCircle((int)(rightCup.x - 0.7f * s), (int)(rightCup.y - 1.0f * s), 4.3f * s, m.bikiniColor);
    DrawLineEx({ leftCup.x + 3.5f * s, leftCup.y + 0.5f * s }, { rightCup.x - 3.5f * s, rightCup.y + 0.5f * s }, 1.7f * s, m.bikiniColor);

    float armSwing = sinf(now * 4.0f + m.phase) * 5.0f * s;
    Vector2 rightHand = { p.x + 21.5f * s, p.y - 8.5f * s + armSwing };
    DrawLineEx({ p.x + 10.0f * s, p.y - 5.5f * s }, rightHand, 3.8f * s, skin);
    DrawCircle((int)rightHand.x, (int)rightHand.y, 3.5f * s, skin);
    DrawLineEx({ p.x - 10.0f * s, p.y - 5.5f * s }, { p.x - 19.5f * s, p.y + 9.0f * s - armSwing * 0.5f }, 3.8f * s, skin);

    if (m.hasWand) {
        Vector2 wandTip = { rightHand.x + 15.0f * s, rightHand.y - 20.0f * s };
        DrawLineEx(rightHand, wandTip, 2.5f * s, GOLD);
        DrawSparkleStar(wandTip, 7.5f * s, YELLOW);
    }

    Vector2 head = { p.x, p.y - 25.5f * s };
    DrawCircle((int)head.x, (int)head.y, 16.0f * s, skin);
    DrawCircle((int)(head.x - 8.0f * s), (int)(head.y - 11.0f * s), 9.5f * s, m.hairColor);
    DrawCircle((int)(head.x + 8.0f * s), (int)(head.y - 11.0f * s), 9.5f * s, m.hairColor);

    DrawTiara({ head.x, head.y - 15.5f * s }, s, m.tiaraStyle, now);

    for (int side = -1; side <= 1; side += 2) {
        float ex = head.x + side * 5.8f * s;
        float ey = head.y - 1.0f * s;
        DrawCircle((int)ex, (int)ey, 3.5f * s, { 35, 25, 65, 255 });
        DrawCircle((int)(ex + 0.9f * s), (int)(ey - 1.1f * s), 1.3f * s, WHITE);
        DrawCircle((int)(head.x + side * 8.8f * s), (int)(head.y + 4.2f * s), 2.4f * s, Fade(PINK, 0.7f));
    }
    DrawRing({ head.x + 0.7f * s, head.y + 4.8f * s }, 2.5f * s, 4.0f * s, 18.0f, 162.0f, 12, { 220, 75, 115, 255 });

    if (!m.speech.empty() && m.speechTimer > 0.0f) {
        int fs = std::max(14, (int)(15.0f * s));
        int tw = MeasureText(m.speech.c_str(), fs);
        float bw = (float)tw + 24.0f;
        float bh = (float)fs + 14.0f;
        float bx = std::max(14.0f, std::min(1080.0f - bw - 14.0f, p.x - bw * 0.5f));
        float by = std::max(78.0f, head.y - 32.0f * s - bh);
        Rectangle box = { bx, by, bw, bh };
        DrawRectangleRounded(box, 0.35f, 10, Fade(WHITE, 0.95f));
        DrawRectangleRoundedLinesEx(box, 0.35f, 10, 2.0f, m.tailColor);
        DrawText(m.speech.c_str(), (int)(bx + 12.0f), (int)(by + 7.0f), fs, { 28, 22, 52, 255 });
    }
}

static void DrawSmallFish(const Fish& f, float now) {
    float dir = (cosf(f.heading) >= 0.0f) ? 1.0f : -1.0f;
    float wag = sinf(f.phase * 1.4f) * 3.0f;
    float s = f.size;

    if (f.type == FishType::SEAHORSE) {
        float bob = sinf(now * 3.5f + f.phase) * 2.5f;
        Vector2 c = { f.pos.x, f.pos.y + bob };
        Color body = { 245, 175, 70, 255 };
        DrawCircle((int)c.x, (int)(c.y - 9.0f), s * 0.45f, body);
        DrawLineEx({ c.x + dir * 3.0f, c.y - 8.0f }, { c.x + dir * 10.0f, c.y - 6.0f }, 3.2f, body);
        DrawEllipse((int)(c.x - dir * 1.0f), (int)(c.y + 1.0f), s * 0.48f, s * 0.72f, body);
        DrawLineEx({ c.x, c.y + 7.0f }, { c.x - dir * 5.0f, c.y + 14.0f }, 3.0f, body);
        DrawCircle((int)(c.x - dir * 5.0f), (int)(c.y + 15.0f), 2.5f, Fade(body, 0.8f));
        DrawCircle((int)(c.x + dir * 2.0f), (int)(c.y - 10.0f), 2.2f, WHITE);
        DrawCircle((int)(c.x + dir * 2.5f), (int)(c.y - 10.0f), 1.1f, BLACK);
    } else if (f.type == FishType::PUFFER) {
        Color body = { 248, 214, 82, 255 };
        for (int k = 0; k < 8; k++) {
            float ang = k * (2.0f * PI / 8.0f) + now * 0.6f;
            DrawLineEx(f.pos, { f.pos.x + cosf(ang) * (s + 4.0f), f.pos.y + sinf(ang) * (s + 4.0f) }, 1.6f, { 210, 165, 45, 255 });
        }
        DrawTriangle({ f.pos.x - dir * s * 0.85f, f.pos.y }, { f.pos.x - dir * s * 1.45f, f.pos.y - 5.0f + wag }, { f.pos.x - dir * s * 1.45f, f.pos.y + 5.0f + wag }, GOLD);
        DrawCircle((int)f.pos.x, (int)f.pos.y, s * 0.88f, body);
        DrawCircle((int)(f.pos.x + dir * s * 0.35f), (int)(f.pos.y - 2.0f), 2.5f, WHITE);
        DrawCircle((int)(f.pos.x + dir * s * 0.4f), (int)(f.pos.y - 2.0f), 1.2f, BLACK);
    } else {
        Color body = (f.type == FishType::ANGELFISH) ? Color{ 235, 195, 70, 255 } :
                     (f.type == FishType::GOLDFISH) ? Color{ 255, 130, 50, 255 } :
                     Color{ 255, 112, 35, 255 };
        DrawTriangle({ f.pos.x - dir * s * 0.8f, f.pos.y }, { f.pos.x - dir * s * 1.45f, f.pos.y - s * 0.55f + wag }, { f.pos.x - dir * s * 1.45f, f.pos.y + s * 0.55f + wag }, YELLOW);
        DrawEllipse((int)f.pos.x, (int)f.pos.y, s, s * 0.62f, body);
        if (f.type == FishType::CLOWNFISH) {
            DrawRectangle((int)(f.pos.x - 2.0f), (int)(f.pos.y - s * 0.5f), 3, (int)(s * 1.0f), WHITE);
        }
        DrawCircle((int)(f.pos.x + dir * s * 0.48f), (int)(f.pos.y - 2.0f), 2.3f, WHITE);
        DrawCircle((int)(f.pos.x + dir * s * 0.52f), (int)(f.pos.y - 2.0f), 1.1f, BLACK);
    }

    if (f.acc == SugarAccessory::HAT) {
        DrawTriangle({ f.pos.x - 7.0f, f.pos.y - s * 0.6f }, { f.pos.x, f.pos.y - s * 1.75f }, { f.pos.x + 7.0f, f.pos.y - s * 0.6f }, PINK);
        DrawCircle((int)f.pos.x, (int)(f.pos.y - s * 1.75f), 2.5f, GOLD);
    } else if (f.acc == SugarAccessory::WAND) {
        DrawLineEx({ f.pos.x + dir * s * 0.7f, f.pos.y }, { f.pos.x + dir * s * 1.5f, f.pos.y - 10.0f }, 2.0f, GOLD);
        DrawSparkleStar({ f.pos.x + dir * s * 1.5f, f.pos.y - 10.0f }, 5.0f, YELLOW);
    } else if (f.acc == SugarAccessory::FORK) {
        DrawLineEx({ f.pos.x + dir * s * 0.7f, f.pos.y + 2.0f }, { f.pos.x + dir * s * 1.4f, f.pos.y + 7.0f }, 2.2f, LIGHTGRAY);
    }
}

static void DrawCrab(const CrabBoss& c) {
    if (!c.active) return;
    Color mainCol = (c.flash > 0.0f) ? WHITE : Color{ 210, 48, 52, 255 };
    Color darkCol = (c.flash > 0.0f) ? LIGHTGRAY : Color{ 140, 22, 28, 255 };

    DrawEllipse((int)c.pos.x, (int)(c.pos.y + 10.0f), 28.0f, 6.0f, Fade(BLACK, 0.3f));
    for (int i = -1; i <= 1; i++) {
        DrawLineEx({ c.pos.x - 16.0f, c.pos.y + i * 4.0f }, { c.pos.x - 29.0f, c.pos.y + 7.0f + i * 3.0f }, 2.8f, darkCol);
        DrawLineEx({ c.pos.x + 16.0f, c.pos.y + i * 4.0f }, { c.pos.x + 29.0f, c.pos.y + 7.0f + i * 3.0f }, 2.8f, darkCol);
    }
    DrawCircle((int)(c.pos.x - 26.0f), (int)(c.pos.y - 12.0f), 8.5f, mainCol);
    DrawCircle((int)(c.pos.x + 26.0f), (int)(c.pos.y - 12.0f), 8.5f, mainCol);
    DrawEllipse((int)c.pos.x, (int)c.pos.y, 22.0f, 13.0f, mainCol);
    DrawCircle((int)(c.pos.x - 8.0f), (int)(c.pos.y - 18.0f), 4.0f, WHITE);
    DrawCircle((int)(c.pos.x + 8.0f), (int)(c.pos.y - 18.0f), 4.0f, WHITE);
    DrawCircle((int)(c.pos.x - 8.0f), (int)(c.pos.y - 19.0f), 1.8f, BLACK);
    DrawCircle((int)(c.pos.x + 8.0f), (int)(c.pos.y - 19.0f), 1.8f, BLACK);

    DrawRectangle((int)c.pos.x - 22, (int)c.pos.y - 34, 44, 5, BLACK);
    DrawRectangle((int)c.pos.x - 22, (int)c.pos.y - 34, (int)(44.0f * (float)c.hp / c.maxHp), 5, LIME);
    DrawText(TextFormat("CRAB %d/%d (+$100)", c.hp, c.maxHp), (int)c.pos.x - 38, (int)c.pos.y - 48, 11, YELLOW);
}

static void DrawShark(const SharkEnemy& sh) {
    if (!sh.active) return;
    float dir = (cosf(sh.heading) >= 0.0f) ? 1.0f : -1.0f;
    float wag = sinf(sh.phase * 7.0f) * 6.0f;
    Color body = (sh.flash > 0.0f) ? WHITE : Color{ 98, 122, 148, 255 };
    Color fin  = (sh.flash > 0.0f) ? LIGHTGRAY : Color{ 68, 88, 112, 255 };

    DrawTriangle({ sh.pos.x - dir * 20.0f, sh.pos.y }, { sh.pos.x - dir * 34.0f, sh.pos.y - 11.0f + wag }, { sh.pos.x - dir * 34.0f, sh.pos.y + 11.0f + wag }, fin);
    DrawTriangle({ sh.pos.x - dir * 3.0f, sh.pos.y - 8.0f }, { sh.pos.x - dir * 11.0f, sh.pos.y - 19.0f }, { sh.pos.x + dir * 6.0f, sh.pos.y - 8.0f }, fin);
    DrawEllipse((int)sh.pos.x, (int)sh.pos.y, 23.0f, 10.0f, body);
    DrawEllipse((int)(sh.pos.x + dir * 2.0f), (int)(sh.pos.y + 4.0f), 18.0f, 4.5f, { 225, 236, 246, 255 });
    DrawCircle((int)(sh.pos.x + dir * 12.0f), (int)(sh.pos.y - 3.0f), 2.5f, WHITE);
    DrawCircle((int)(sh.pos.x + dir * 12.5f), (int)(sh.pos.y - 3.0f), 1.3f, BLACK);

    DrawRectangle((int)sh.pos.x - 24, (int)sh.pos.y - 28, 48, 5, BLACK);
    DrawRectangle((int)sh.pos.x - 24, (int)sh.pos.y - 28, (int)(48.0f * (float)sh.hp / sh.maxHp), 5, RED);
    DrawText(TextFormat("SHARK %d/%d", sh.hp, sh.maxHp), (int)sh.pos.x - 26, (int)sh.pos.y - 40, 11, SKYBLUE);
}

static void DrawOutsideProp(const OutsideProp& prop, float now) {
    if (prop.kind == 0) {
        DrawEllipse((int)prop.pos.x, (int)(prop.pos.y + 4.0f), 24.0f * prop.scale, 7.0f * prop.scale, Fade(BLACK, 0.25f));
        DrawCircle((int)(prop.pos.x - 8.0f * prop.scale), (int)(prop.pos.y - 6.0f * prop.scale), 13.0f * prop.scale, prop.color);
        DrawCircle((int)(prop.pos.x + 8.0f * prop.scale), (int)(prop.pos.y - 5.0f * prop.scale), 11.0f * prop.scale, prop.color);
        DrawCircle((int)prop.pos.x, (int)(prop.pos.y - 10.0f * prop.scale), 14.0f * prop.scale, prop.color);
    } else {
        for (int b = -1; b <= 1; b++) {
            float sway = sinf(now * 2.4f + prop.pos.x * 0.02f + b) * 8.0f;
            DrawLineEx({ prop.pos.x + b * 7.0f, prop.pos.y }, { prop.pos.x + b * 7.0f + sway, prop.pos.y - 54.0f * prop.scale }, 6.5f * prop.scale, { 55, 185, 98, 255 });
        }
    }
}

static void DrawCastleExterior(const GameState& gs, float now) {
    if (!gs.hasCastleExterior) return;
    Color wall = { 250, 225, 245, 255 };
    Color roof = { 215, 120, 195, 255 };
    Color trim = GOLD;
    float s = 1.0f;

    if (gs.ownsPinkCastle && gs.castleColor == CastleColor::PINK_ROYAL) {
        s = 1.35f;
        wall = { 255, 175, 218, 255 };
        roof = { 242, 85, 168, 255 };
        trim = { 255, 232, 130, 255 };
    } else if (gs.castleColor == CastleColor::AQUA_PEARL) {
        wall = { 160, 238, 248, 255 };
        roof = { 45, 165, 215, 255 };
    } else if (gs.castleColor == CastleColor::CORAL_SUNSET) {
        wall = { 255, 195, 155, 255 };
        roof = { 235, 105, 85, 255 };
    } else if (gs.castleColor == CastleColor::LAVENDER_MIST) {
        wall = { 218, 192, 252, 255 };
        roof = { 142, 92, 215, 255 };
    }

    Vector2 p = gs.castlePos;
    float w = 126.0f * s;
    float h = 104.0f * s;

    DrawEllipse((int)p.x, (int)(p.y + 6.0f), w * 0.68f, 12.0f, Fade(BLACK, 0.25f));
    DrawRectangleRounded({ p.x - w * 0.5f, p.y - h, w, h }, 0.12f, 8, wall);
    DrawRectangle((int)(p.x - w * 0.5f), (int)(p.y - h * 0.52f), (int)w, (int)(7.0f * s), trim);

    float tw = 24.0f * s;
    float th = h * 1.32f;
    DrawRectangleRounded({ p.x - w * 0.64f, p.y - th, tw, th }, 0.2f, 6, wall);
    DrawRectangleRounded({ p.x + w * 0.64f - tw, p.y - th, tw, th }, 0.2f, 6, wall);

    DrawCircle((int)p.x, (int)(p.y - h), 28.0f * s, roof);
    DrawTriangle({ p.x - 16.0f * s, p.y - h - 22.0f * s }, { p.x, p.y - h - 54.0f * s }, { p.x + 16.0f * s, p.y - h - 22.0f * s }, roof);
    DrawTriangle({ p.x - w * 0.68f, p.y - th }, { p.x - w * 0.52f, p.y - th - 34.0f * s }, { p.x - w * 0.36f, p.y - th }, roof);
    DrawTriangle({ p.x + w * 0.36f, p.y - th }, { p.x + w * 0.52f, p.y - th - 34.0f * s }, { p.x + w * 0.68f, p.y - th }, roof);

    DrawHeartShape({ p.x, p.y - h * 0.72f }, 7.5f * s, { 255, 95, 165, 255 });
    Rectangle door = { p.x - 17.0f * s, p.y - 44.0f * s, 34.0f * s, 44.0f * s };
    DrawRectangleRounded(door, 0.45f, 8, { 125, 42, 102, 255 });
    DrawRectangleRoundedLinesEx(door, 0.45f, 8, 2.2f * s, trim);
    DrawText("CASTLE", (int)(p.x - 25.0f * s), (int)(p.y - 62.0f * s), 12, YELLOW);

    float hBob = sinf(now * 3.0f) * 5.0f;
    DrawHeartShape({ p.x - w * 0.55f, p.y - th - 46.0f * s + hBob }, 6.0f * s, { 255, 120, 185, 255 });
    DrawSparkleStar({ p.x + w * 0.55f, p.y - th - 44.0f * s - hBob }, 7.0f * s, WHITE);
}

static void DrawArchedCastleWindow(Rectangle r, const std::vector<Fish>& fishList, const std::vector<OutsideProp>& props, float now, int seed) {
    float rad = r.width * 0.5f;
    float archCy = r.y + rad;
    Rectangle body = { r.x, archCy, r.width, r.height - rad };

    DrawRectangleGradientV((int)body.x, (int)body.y, (int)body.width, (int)body.height, { 28, 150, 225, 255 }, { 12, 68, 132, 255 });
    DrawCircle((int)(r.x + rad), (int)archCy, rad, { 28, 150, 225, 255 });

    for (int a = 0; a < 3; a++) {
        float ax = r.x + 28.0f + a * 58.0f;
        float sway = sinf(now * 2.5f + a + seed) * 6.0f;
        DrawLineEx({ ax, r.y + r.height - 6.0f }, { ax + sway, r.y + r.height - 52.0f }, 5.0f, { 55, 190, 95, 255 });
    }
    for (size_t i = 0; i < fishList.size() && i < 5; i++) {
        float fx = r.x + 22.0f + fmodf(fishList[i].pos.x * 0.22f + i * 38.0f + seed * 45.0f, r.width - 44.0f);
        float fy = r.y + 34.0f + fmodf(fishList[i].pos.y * 0.25f + i * 27.0f, r.height - 68.0f);
        DrawEllipse((int)fx, (int)fy, 7.0f, 4.2f, ORANGE);
        DrawTriangle({ fx - 6.5f, fy }, { fx - 11.0f, fy - 3.5f }, { fx - 11.0f, fy + 3.5f }, YELLOW);
    }
    for (int s = 0; s < 4; s++) {
        float sx = r.x + 30.0f + ((s * 47 + seed * 31) % (int)std::max(20.0f, r.width - 60.0f));
        float sy = r.y + 30.0f + ((s * 39 + (int)(now * 25.0f)) % (int)std::max(20.0f, r.height - 60.0f));
        DrawSparkleStar({ sx, sy }, 4.5f, Fade(WHITE, 0.85f));
    }
    (void)props;

    DrawRectangleLinesEx(body, 4.0f, { 255, 175, 215, 255 });
    DrawRing({ r.x + rad, archCy }, rad - 4.0f, rad + 2.0f, 180.0f, 360.0f, 24, { 255, 175, 215, 255 });
    DrawLineEx({ r.x + rad, r.y }, { r.x + rad, r.y + r.height }, 2.5f, { 255, 195, 225, 255 });
    DrawLineEx({ r.x, archCy + 28.0f }, { r.x + r.width, archCy + 28.0f }, 2.5f, { 255, 195, 225, 255 });
}

static void DrawTeaTableWithItems(Vector2 p) {
    float tableTopY = p.y - 24.0f;

    DrawRectangle((int)p.x - 42, (int)tableTopY + 8, 7, 16, { 110, 62, 32, 255 });
    DrawRectangle((int)p.x + 35, (int)tableTopY + 8, 7, 16, { 110, 62, 32, 255 });
    DrawRectangleRounded({ p.x - 50, tableTopY, 100, 9 }, 0.3f, 6, { 165, 102, 56, 255 });

    float potX = p.x - 24.0f;
    float potY = tableTopY - 8.0f;
    DrawEllipse((int)potX, (int)potY, 11.0f, 9.0f, { 255, 165, 205, 255 });
    DrawCircle((int)potX, (int)(potY - 10.0f), 3.5f, GOLD);
    DrawLineEx({ potX + 10.0f, potY }, { potX + 18.0f, potY - 5.0f }, 2.8f, { 255, 165, 205, 255 });

    float cakeXs[] = { p.x + 12.0f, p.x + 32.0f };
    Color frostCols[] = { PINK, SKYBLUE };
    for (int i = 0; i < 2; i++) {
        float cx = cakeXs[i];
        DrawTriangle({ cx - 6.0f, tableTopY }, { cx + 6.0f, tableTopY }, { cx + 4.5f, tableTopY - 8.0f }, { 235, 185, 130, 255 });
        DrawTriangle({ cx - 6.0f, tableTopY }, { cx + 4.5f, tableTopY - 8.0f }, { cx - 4.5f, tableTopY - 8.0f }, { 235, 185, 130, 255 });
        DrawCircle((int)cx, (int)(tableTopY - 10.0f), 6.2f, frostCols[i]);
        DrawCircle((int)cx, (int)(tableTopY - 16.0f), 2.3f, RED);
    }

    DrawText("TEA TABLE", (int)p.x - 30, (int)tableTopY - 34, 11, GOLD);
}

static void DrawFurnitureItem(const CastleFurniture& item, float now) {
    Vector2 p = item.pos;
    if (item.kind == 0) {
        DrawRectangle((int)p.x - 56, (int)p.y - 168, 112, 168, { 118, 68, 36, 255 });
        DrawRectangleLinesEx({ p.x - 56, p.y - 168, 112, 168 }, 3.0f, { 72, 38, 18, 255 });
        Color bookCols[] = { RED, SKYBLUE, PINK, GOLD, LIME, PURPLE, ORANGE };
        for (int shelf = 0; shelf < 4; shelf++) {
            float sy = p.y - 38.0f - shelf * 36.0f;
            DrawRectangle((int)p.x - 50, (int)sy, 100, 6, { 85, 46, 22, 255 });
            for (int b = 0; b < 6; b++) {
                float bx = p.x - 46.0f + b * 15.0f;
                float bh = 22.0f + (float)((b + shelf) % 3) * 4.0f;
                DrawRectangle((int)bx, (int)(sy - bh), 11, (int)bh, bookCols[(b + shelf) % 7]);
            }
        }
        DrawText("BOOKSHELF (CLICK)", (int)p.x - 52, (int)p.y - 184, 11, YELLOW);
    } else if (item.kind == 1) {
        DrawRectangle((int)p.x - 42, (int)p.y - 44, 84, 30, { 250, 175, 212, 255 });
        DrawRectangle((int)p.x - 38, (int)p.y - 14, 7, 14, GOLD);
        DrawRectangle((int)p.x + 31, (int)p.y - 14, 7, 14, GOLD);
        DrawEllipse((int)p.x, (int)(p.y - 78), 28.0f, 32.0f, { 175, 240, 255, 255 });
        DrawRing({ p.x, p.y - 78 }, 28.0f, 33.0f, 0.0f, 360.0f, 28, GOLD);
        DrawSparkleStar({ p.x + 14.0f, p.y - 90.0f }, 5.0f + sinf(now * 5.0f) * 1.5f, WHITE);
        DrawText("VANITY", (int)p.x - 22, (int)p.y - 122, 11, PINK);
    } else if (item.kind == 2) {
        DrawRectangle((int)p.x - 52, (int)p.y - 44, 104, 24, { 175, 62, 138, 255 });
        DrawRectangle((int)p.x - 48, (int)p.y - 22, 96, 16, { 215, 92, 172, 255 });
        DrawRectangle((int)p.x - 58, (int)p.y - 34, 14, 28, { 145, 42, 110, 255 });
        DrawRectangle((int)p.x + 44, (int)p.y - 34, 14, 28, { 145, 42, 110, 255 });
        DrawText("COUCH", (int)p.x - 20, (int)p.y - 60, 11, PINK);
    } else if (item.kind == 3) {
        DrawTeaTableWithItems(p);
    } else {
        DrawEllipse((int)p.x, (int)(p.y - 6), 24.0f, 12.0f, { 195, 72, 132, 255 });
        DrawCircle((int)p.x, (int)(p.y - 14), 9.0f, { 252, 248, 238, 255 });
        DrawCircle((int)(p.x - 2.5f), (int)(p.y - 16.5f), 2.8f, WHITE);
        DrawText("PEARL CLAM", (int)p.x - 34, (int)p.y - 36, 11, WHITE);
    }
}

static void DrawTopHud(const GameState& gs, const Mermaid& serena, int fishCount, int mermaidCount, float now) {
    DrawRectangle(0, 0, gs.screenWidth, 72, Fade({ 18, 36, 62, 255 }, 0.92f));
    DrawLine(0, 72, gs.screenWidth, 72, SKYBLUE);

    DrawCircle(42, 36, 28.0f, { 40, 25, 70, 255 });
    DrawCircleLines(42, 36, 28.0f, GOLD);
    DrawCircle(42, 33, 14.0f, { 255, 224, 202, 255 });
    DrawCircle(36, 23, 8.0f, serena.hairColor);
    DrawCircle(48, 23, 8.0f, serena.hairColor);
    if (serena.tiaraStyle > 0) DrawTiara({ 42, 15 }, 0.55f, serena.tiaraStyle, now);
    DrawCircle(38, 33, 2.2f, BLACK);
    DrawCircle(46, 33, 2.2f, BLACK);
    DrawRing({ 42, 37 }, 2.5f, 4.0f, 20.0f, 160.0f, 10, RED);

    DrawText("SERENA", 78, 12, 15, PINK);
    DrawText(TextFormat("LV %d", gs.level), 78, 31, 18, LIME);
    DrawText(TextFormat("Coins: $%d | Earned: $%d (Next LV: $%d) | XP: %d | Fish: %d | Mermaids: %d",
                        gs.coins, gs.totalCoinsEarned, gs.nextLevelCoins, gs.xp, fishCount, mermaidCount),
             145, 25, 16, GOLD);

    Rectangle shopBtn = { (float)gs.screenWidth - 155, 15, 135, 42 };
    DrawRectangleRounded(shopBtn, 0.25f, 10, ORANGE);
    DrawRectangleRoundedLinesEx(shopBtn, 0.25f, 10, 2.0f, WHITE);
    DrawText(gs.shopOpen ? "CLOSE [S]" : "SHOP [S]", (int)shopBtn.x + 20, (int)shopBtn.y + 11, 18, WHITE);

    if (gs.insideCastle) {
        Rectangle exitBtn = { (float)gs.screenWidth - 310, 15, 145, 42 };
        DrawRectangleRounded(exitBtn, 0.25f, 10, DARKBLUE);
        DrawRectangleRoundedLinesEx(exitBtn, 0.25f, 10, 2.0f, SKYBLUE);
        DrawText("EXIT CASTLE", (int)exitBtn.x + 16, (int)exitBtn.y + 12, 16, WHITE);
    }
}

static void DrawCatalogModal(const GameState& gs) {
    if (!gs.shopOpen) return;
    DrawRectangle(0, 0, gs.screenWidth, gs.screenHeight, Fade(BLACK, 0.55f));
    Rectangle panel = { 130, 86, 820, 570 };
    DrawRectangleRounded(panel, 0.05f, 14, { 22, 42, 74, 255 });
    DrawRectangleRoundedLinesEx(panel, 0.05f, 14, 2.5f, SKYBLUE);
    DrawText("AQUARIUM SIMULATOR & CASTLE CATALOG (Every +$200 Earned = Level Up & New Mermaid!)",
             165, 102, 17, GOLD);

    DrawText("CASTLES (Pink Castle = Most Expensive + Bookshelf & Sugar!):", 155, 134, 15, PINK);
    Rectangle bPink  = { 155, 156, 185, 36 };
    Rectangle bAqua  = { 350, 156, 150, 36 };
    Rectangle bCoral = { 510, 156, 150, 36 };
    Rectangle bLav   = { 670, 156, 155, 36 };
    DrawRectangleRounded(bPink, 0.2f, 8, MAGENTA);  DrawText("Pink Castle $180", 167, 166, 14, WHITE);
    DrawRectangleRounded(bAqua, 0.2f, 8, DARKBLUE); DrawText("Aqua Castle $90", 362, 166, 14, WHITE);
    DrawRectangleRounded(bCoral, 0.2f, 8, MAROON);  DrawText("Coral Castle $80", 522, 166, 14, WHITE);
    DrawRectangleRounded(bLav, 0.2f, 8, PURPLE);   DrawText("Lilac Castle $75", 682, 166, 14, WHITE);

    DrawText("INSIDE CASTLE FURNITURE:", 155, 206, 15, SKYBLUE);
    Rectangle fShelf    = { 155, 228, 140, 34 };
    Rectangle fVanity   = { 305, 228, 140, 34 };
    Rectangle fCouch    = { 455, 228, 135, 34 };
    Rectangle fTeaTable = { 600, 228, 165, 34 };
    Rectangle fClam     = { 775, 228, 145, 34 };
    DrawRectangleRounded(fShelf, 0.2f, 8, BROWN);      DrawText("Bookshelf $45", 168, 238, 13, WHITE);
    DrawRectangleRounded(fVanity, 0.2f, 8, PINK);      DrawText("Big Vanity $50", 316, 238, 13, BLACK);
    DrawRectangleRounded(fCouch, 0.2f, 8, MAROON);     DrawText("Couch $45", 472, 238, 13, WHITE);
    DrawRectangleRounded(fTeaTable, 0.2f, 8, ORANGE);  DrawText("Tea Table (Tea+Cakes) $40", 606, 238, 12, WHITE);
    DrawRectangleRounded(fClam, 0.2f, 8, DARKBLUE);   DrawText("Pearl Clam $35", 788, 238, 13, WHITE);

    DrawText("OUTSIDE TANK ROCKS (Various Colors) & ALGAE:", 155, 278, 15, LIME);
    Rectangle rPink  = { 155, 300, 115, 34 };
    Rectangle rBlue  = { 278, 300, 115, 34 };
    Rectangle rGold  = { 401, 300, 115, 34 };
    Rectangle rPurp  = { 524, 300, 115, 34 };
    Rectangle bAlgae = { 655, 300, 145, 34 };
    DrawRectangleRounded(rPink, 0.2f, 8, PINK);       DrawText("Pink Rock $15", 165, 310, 13, BLACK);
    DrawRectangleRounded(rBlue, 0.2f, 8, SKYBLUE);    DrawText("Blue Rock $15", 288, 310, 13, BLACK);
    DrawRectangleRounded(rGold, 0.2f, 8, GOLD);       DrawText("Gold Rock $20", 411, 310, 13, BLACK);
    DrawRectangleRounded(rPurp, 0.2f, 8, PURPLE);     DrawText("Lilac Rock $15", 532, 310, 13, WHITE);
    DrawRectangleRounded(bAlgae, 0.2f, 8, DARKGREEN); DrawText("Buy Algae $15", 672, 310, 13, WHITE);

    DrawText("MERMAID WANDS & TIARAS:", 155, 352, 15, GOLD);
    Rectangle wBtn  = { 155, 374, 175, 36 };
    Rectangle t1Btn = { 342, 374, 155, 36 };
    Rectangle t2Btn = { 509, 374, 155, 36 };
    Rectangle t3Btn = { 676, 374, 155, 36 };
    DrawRectangleRounded(wBtn, 0.2f, 8, GOLD);     DrawText("Magic Wand $35", 172, 384, 14, BLACK);
    DrawRectangleRounded(t1Btn, 0.2f, 8, PINK);    DrawText("Pink Tiara $30", 356, 384, 14, BLACK);
    DrawRectangleRounded(t2Btn, 0.2f, 8, SKYBLUE); DrawText("Aqua Tiara $35", 522, 384, 14, BLACK);
    DrawRectangleRounded(t3Btn, 0.2f, 8, ORANGE);  DrawText("Royal Tiara $50", 688, 384, 14, WHITE);

    DrawText("Tip: Double-click & drag a mermaid onto the castle to teleport inside! Feed 5x for new fish. Crab = 3 clicks ($100). Shark = 10 clicks (200 XP).",
             155, 435, 13, Fade(WHITE, 0.9f));
    DrawText("Unlockable Mermaids on Every Level Up (+$200 Earned): Ariel -> Jasmine -> Rarity -> Marina -> Coral...",
             155, 462, 14, PINK);
    DrawText("Inside Castle: Click Bookshelf for Fork/Wand/Hat for Sugar! Click Windows to peek outside.",
             155, 490, 14, SKYBLUE);
}

int main() {
    srand((unsigned int)time(NULL));
    GameState gs;

    InitWindow(gs.screenWidth, gs.screenHeight, "Aquarium Simulator");
    SetTargetFPS(60);

    std::vector<Particle> particles;
    for (int i = 0; i < 65; i++) {
        int kind = i % 4;
        Color c = (kind == 0) ? Fade(SKYBLUE, 0.7f) :
                  (kind == 1) ? WHITE :
                  (kind == 2) ? Color{ 255, 120, 185, 255 } :
                  Color{ 65, 195, 105, 255 };
        particles.push_back({
            { (float)(rand() % gs.screenWidth), (float)(rand() % gs.screenHeight) },
            -(0.6f + (rand() % 14) * 0.1f),
            ((rand() % 11) - 5) * 0.08f,
            (kind == 2) ? 9.0f : (kind == 1) ? 6.0f : 5.0f,
            0.85f,
            (float)i * 0.7f,
            kind,
            c
        });
    }

    Mermaid serena = {
        "Serena", { 290.0f, 355.0f }, { 1.2f, 0.3f }, { 420.0f, 340.0f },
        0.0f, 0.0f, 2.0f, 1.45f, 0.0f,
        false, false, false, 1,
        { 250, 214, 92, 255 }, { 42, 198, 212, 255 }, { 255, 115, 175, 255 },
        "HI my name is Serena", 999.0f
    };

    Mermaid pinkMermaid = {
        "Pinky", { 790.0f, 355.0f }, { -1.2f, -0.25f }, { 650.0f, 360.0f },
        PI, 1.7f, 2.2f, 1.45f, 0.0f,
        true, false, false, 2,
        { 255, 125, 190, 255 }, { 235, 95, 175, 255 }, { 95, 215, 235, 255 },
        "", 0.0f
    };

    std::vector<Mermaid> tankMermaids;
    tankMermaids.push_back(serena);
    tankMermaids.push_back(pinkMermaid);

    struct MermaidUnlockSpec {
        std::string name;
        bool isPinkHair;
        Color hair;
        Color tail;
        Color bikini;
    };
    std::vector<MermaidUnlockSpec> unlockQueue = {
        { "Ariel",   false, { 235, 72, 65, 255 },   { 38, 212, 152, 255 }, { 175, 95, 225, 255 } },
        { "Jasmine", false, { 45, 35, 65, 255 },    { 55, 165, 245, 255 }, { 255, 195, 75, 255 } },
        { "Rarity",  true,  { 175, 120, 245, 255 }, { 230, 215, 255, 255 }, { 145, 225, 245, 255 } },
        { "Marina",  true,  { 255, 155, 205, 255 }, { 70, 190, 235, 255 }, { 255, 130, 185, 255 } },
        { "Coral",   false, { 248, 205, 95, 255 },  { 255, 110, 145, 255 }, { 65, 215, 195, 255 } }
    };
    const char* extraNames[] = { "Luna", "Pearl", "Oceana", "Sapphire", "Tide" };
    int extraNameIdx = 0;

    std::vector<Fish> tankFish;
    tankFish.push_back({
        { 520.0f, 340.0f }, { 1.4f, 0.3f }, RandomAquariumSpot(gs.screenWidth),
        0.0f, 0.0f, 10.5f, 1.8f, FishType::CLOWNFISH, "Pip", SugarAccessory::NONE, "", 0.0f
    });

    Fish sugarFish = {
        { 540.0f, 390.0f }, { 1.2f, 0.25f }, { 480.0f, 360.0f },
        0.0f, 0.4f, 12.5f, 2.0f, FishType::GOLDFISH, "Sugar", SugarAccessory::NONE,
        "Hi my name is Sugar", 5.0f
    };

    std::vector<FoodPellet> foods;
    std::vector<FloatingPopup> popups;
    std::vector<OutsideProp> outsideProps = {
        { 0, { 210.0f, SandHeightAt(210.0f, gs.screenWidth) }, { 135, 145, 165, 255 }, 1.1f },
        { 1, { 340.0f, SandHeightAt(340.0f, gs.screenWidth) }, GREEN, 1.0f },
        { 1, { 690.0f, SandHeightAt(690.0f, gs.screenWidth) }, GREEN, 1.15f }
    };

    std::vector<CastleFurniture> castleFurniture = {
        { 0, { 275.0f, 596.0f }, false },
        { 1, { 420.0f, 596.0f }, false },
        { 2, { 565.0f, 596.0f }, false },
        { 3, { 695.0f, 596.0f }, false },
        { 4, { 815.0f, 596.0f }, false }
    };

    CrabBoss crab;
    SharkEnemy shark;

    std::vector<FishType> speciesRotation = {
        FishType::CLOWNFISH, FishType::SEAHORSE, FishType::PUFFER,
        FishType::ANGELFISH, FishType::GOLDFISH
    };
    const char* fishNames[] = { "Nemo", "Pippa", "Puffy", "Sunny", "Goldie" };

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        float now = (float)GetTime();
        Vector2 mouse = GetMousePosition();

        for (auto& pt : particles) {
            pt.phase += dt * 3.0f;
            pt.pos.y += pt.vy;
            pt.pos.x += pt.vx + sinf(pt.phase) * 0.35f;
            if (pt.pos.y < 76.0f) {
                pt.pos.y = (float)gs.screenHeight - 25.0f;
                pt.pos.x = (float)(rand() % gs.screenWidth);
            }
            if (pt.pos.x < 10.0f) pt.pos.x = (float)gs.screenWidth - 10.0f;
            if (pt.pos.x > (float)gs.screenWidth - 10.0f) pt.pos.x = 10.0f;
        }

        for (size_t i = 0; i < popups.size(); ) {
            popups[i].pos.y += popups[i].vy * dt;
            popups[i].life -= dt;
            if (popups[i].life <= 0.0f) popups.erase(popups.begin() + i);
            else ++i;
        }

        if (gs.bookshelfBannerTimer > 0.0f) {
            gs.bookshelfBannerTimer -= dt;
        }

        if (gs.onEntryScreen) {
            serena.pos = { 285.0f, 345.0f + sinf(now * 2.0f) * 8.0f };
            serena.scale = 1.45f;
            serena.speech = "HI my name is Serena";
            serena.speechTimer = 999.0f;

            pinkMermaid.pos = { 795.0f, 345.0f + cosf(now * 2.0f) * 8.0f };
            pinkMermaid.scale = 1.45f;
            pinkMermaid.speech = "";

            Rectangle enterBtn = { (float)gs.screenWidth * 0.5f - 155.0f, 485.0f, 310.0f, 68.0f };
            bool clickedEnter = IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(mouse, enterBtn);
            if (IsKeyPressed(KEY_ENTER) || clickedEnter) {
                gs.onEntryScreen = false;
                for (auto& mm : tankMermaids) {
                    mm.scale = 0.88f;
                    mm.inCastle = false;
                    mm.pos = RandomAquariumSpot(gs.screenWidth);
                    mm.target = RandomAquariumSpot(gs.screenWidth);
                    mm.speech = "Welcome to our aquarium!";
                    mm.speechTimer = 4.0f;
                }
            }

            BeginDrawing();
            DrawRectangleGradientV(0, 0, gs.screenWidth, gs.screenHeight, { 18, 138, 205, 255 }, { 24, 78, 132, 255 });
            DrawCircle(220, 140, 190.0f, Fade({ 120, 255, 210, 255 }, 0.16f));
            DrawCircle(860, 160, 210.0f, Fade({ 140, 225, 255, 255 }, 0.16f));

            for (const auto& pt : particles) {
                if (pt.kind == 0) {
                    DrawCircle((int)pt.pos.x, (int)pt.pos.y, pt.radius * 1.4f, Fade(SKYBLUE, 0.25f));
                    DrawCircleLines((int)pt.pos.x, (int)pt.pos.y, pt.radius * 1.4f, Fade(WHITE, 0.85f));
                } else if (pt.kind == 1) {
                    DrawSparkleStar(pt.pos, pt.radius * 1.3f, WHITE);
                } else if (pt.kind == 2) {
                    DrawHeartShape(pt.pos, pt.radius * 1.35f, pt.color);
                } else {
                    float sway = sinf(pt.phase) * 7.0f;
                    DrawLineEx({ pt.pos.x, pt.pos.y + 16.0f }, { pt.pos.x + sway, pt.pos.y - 16.0f }, 4.5f, pt.color);
                }
            }

            const char* welcomeTitle = "AQUARIUM SIMULATOR";
            int titleW = MeasureText(welcomeTitle, 34);
            DrawText(welcomeTitle, gs.screenWidth / 2 - titleW / 2 + 2, 54, 34, BLACK);
            DrawText(welcomeTitle, gs.screenWidth / 2 - titleW / 2, 52, 34, { 215, 255, 245, 255 });

            DrawMermaid(serena, now, false, false);
            DrawMermaid(pinkMermaid, now, false, false);

            DrawRectangleRounded(enterBtn, 0.35f, 14, { 45, 195, 235, 255 });
            DrawRectangleRoundedLinesEx(enterBtn, 0.35f, 14, 3.0f, { 210, 255, 220, 255 });
            DrawText("ENTER GAME", (int)enterBtn.x + 76, (int)enterBtn.y + 21, 28, WHITE);

            for (int b = 0; b < 14; b++) {
                float bx = enterBtn.x - 12.0f + ((b * 29 + (int)(now * 35.0f)) % (int)(enterBtn.width + 24.0f));
                float by = enterBtn.y - 10.0f + sinf(now * 4.0f + b) * 10.0f + (b % 3) * 22.0f;
                if (b % 2 == 0) {
                    DrawCircleLines((int)bx, (int)by, 5.5f, WHITE);
                } else {
                    DrawSparkleStar({ bx, by }, 6.0f, { 245, 255, 180, 255 });
                }
            }

            EndDrawing();
            continue;
        }

        if (IsKeyPressed(KEY_S)) gs.shopOpen = !gs.shopOpen;

        while (gs.totalCoinsEarned >= gs.nextLevelCoins) {
            gs.level++;
            gs.nextLevelCoins += 200;

            MermaidUnlockSpec spec;
            if (gs.nextMermaidUnlockIdx < (int)unlockQueue.size()) {
                spec = unlockQueue[gs.nextMermaidUnlockIdx++];
            } else {
                std::string n = extraNames[extraNameIdx % 5];
                extraNameIdx++;
                spec = {
                    n,
                    (extraNameIdx % 2 == 0),
                    { 255, 140, 200, 255 },
                    { 55, 195, 220, 255 },
                    { 255, 180, 95, 255 }
                };
            }

            Mermaid newM = {
                spec.name, RandomAquariumSpot(gs.screenWidth), { 1.3f, 0.25f }, RandomAquariumSpot(gs.screenWidth),
                0.0f, 0.0f, (float)tankMermaids.size(), 0.88f, 0.0f,
                spec.isPinkHair, gs.hasWandUnlocked, false, gs.unlockedTiara,
                spec.hair, spec.tail, spec.bikini,
                "Hi! I'm " + spec.name + "!", 4.5f
            };
            tankMermaids.push_back(newM);

            std::string unlockedMsg = "LEVEL " + std::to_string(gs.level) + "! New Mermaid: " + spec.name + "!";
            SpawnPopup(popups, { (float)gs.screenWidth * 0.5f, 165.0f }, unlockedMsg, LIME);
        }

        for (int i = 0; i < (int)tankMermaids.size(); i++) {
            Mermaid& mm = tankMermaids[i];
            mm.phase += dt * 4.2f;
            if (mm.doubleClickWindow > 0.0f) mm.doubleClickWindow -= dt;
            if (mm.speechTimer > 0.0f && mm.speechTimer < 500.0f) {
                mm.speechTimer -= dt;
                if (mm.speechTimer <= 0.0f) mm.speech = "";
            }

            if (gs.draggedMermaidIdx == i) {
                mm.pos = { mouse.x - gs.dragOffset.x, mouse.y - gs.dragOffset.y };
                mm.pos.x = std::max(55.0f, std::min((float)gs.screenWidth - 55.0f, mm.pos.x));
                mm.pos.y = std::max(105.0f, std::min((float)gs.screenHeight - 135.0f, mm.pos.y));

                if (!gs.insideCastle && gs.hasCastleExterior) {
                    float cScale = (gs.ownsPinkCastle && gs.castleColor == CastleColor::PINK_ROYAL) ? 1.35f : 1.0f;
                    Rectangle castleZone = {
                        gs.castlePos.x - 95.0f * cScale,
                        gs.castlePos.y - 175.0f * cScale,
                        190.0f * cScale,
                        185.0f * cScale
                    };
                    if (CheckCollisionPointRec(mm.pos, castleZone) || CheckCollisionPointRec(mouse, castleZone)) {
                        mm.inCastle = true;
                        gs.insideCastle = true;
                        gs.draggedMermaidIdx = -1;
                        mm.pos = RandomCastleSpot();
                        mm.target = RandomCastleSpot();
                        mm.speech = "Teleported into the castle!";
                        mm.speechTimer = 4.0f;
                        sugarFish.speech = "Hi my name is Sugar";
                        sugarFish.speechTimer = 5.0f;
                        SpawnPopup(popups, { mm.pos.x, mm.pos.y - 50.0f }, mm.name + " teleported into the castle!", PINK);
                        continue;
                    }
                }
            } else {
                mm.aiTimer -= dt;
                if (mm.inCastle) {
                    if (mm.aiTimer <= 0.0f || hypotf(mm.target.x - mm.pos.x, mm.target.y - mm.pos.y) < 30.0f) {
                        mm.target = RandomCastleSpot();
                        mm.aiTimer = 2.4f;
                    }
                    float dx = mm.target.x - mm.pos.x;
                    float dy = mm.target.y - mm.pos.y;
                    float dist = hypotf(dx, dy);
                    if (dist > 2.0f) {
                        mm.vel.x += ((dx / dist) * 1.25f - mm.vel.x) * 0.045f;
                        mm.vel.y += ((dy / dist) * 0.95f - mm.vel.y) * 0.045f;
                    }
                    mm.pos.x += mm.vel.x;
                    mm.pos.y += mm.vel.y;
                    mm.pos.x = std::max(180.0f, std::min(890.0f, mm.pos.x));
                    mm.pos.y = std::max(180.0f, std::min(510.0f, mm.pos.y));
                    mm.heading = LerpAngle(mm.heading, atan2f(mm.vel.y, mm.vel.x), 0.12f);
                } else {
                    if (mm.aiTimer <= 0.0f || hypotf(mm.target.x - mm.pos.x, mm.target.y - mm.pos.y) < 35.0f) {
                        mm.target = RandomAquariumSpot(gs.screenWidth);
                        mm.aiTimer = 2.4f + (float)(rand() % 18) * 0.1f;
                    }
                    float dx = mm.target.x - mm.pos.x;
                    float dy = mm.target.y - mm.pos.y;
                    float dist = hypotf(dx, dy);
                    if (dist > 2.0f) {
                        mm.vel.x += ((dx / dist) * 1.45f - mm.vel.x) * 0.045f;
                        mm.vel.y += ((dy / dist) * 1.15f - mm.vel.y) * 0.045f;
                    }
                    mm.pos.x += mm.vel.x;
                    mm.pos.y += mm.vel.y;
                    float floorLimit = SandHeightAt(mm.pos.x, gs.screenWidth) - 85.0f;
                    if (mm.pos.x < 65.0f || mm.pos.x > (float)gs.screenWidth - 65.0f) mm.vel.x *= -1.0f;
                    if (mm.pos.y < 115.0f) mm.vel.y = fabsf(mm.vel.y);
                    if (mm.pos.y > floorLimit) mm.vel.y = -fabsf(mm.vel.y);
                    mm.heading = LerpAngle(mm.heading, atan2f(mm.vel.y, mm.vel.x), 0.12f);
                }
            }
        }

        for (size_t i = 0; i < tankFish.size(); i++) {
            Fish& f = tankFish[i];
            f.phase += dt * 6.0f;
            f.aiTimer -= dt;

            int nearestFood = -1;
            float bestDist = 99999.0f;
            if (!gs.insideCastle) {
                for (int j = 0; j < (int)foods.size(); j++) {
                    if (foods[j].active) {
                        float d = hypotf(foods[j].pos.x - f.pos.x, foods[j].pos.y - f.pos.y);
                        if (d < bestDist) { bestDist = d; nearestFood = j; }
                    }
                }
            }

            if (nearestFood != -1) {
                float dx = foods[nearestFood].pos.x - f.pos.x;
                float dy = foods[nearestFood].pos.y - f.pos.y;
                float len = hypotf(dx, dy);
                if (len > 0.001f) {
                    f.vel.x += ((dx / len) * 3.1f - f.vel.x) * 0.08f;
                    f.vel.y += ((dy / len) * 3.1f - f.vel.y) * 0.08f;
                }
                if (len < f.size + 8.0f) {
                    foods[nearestFood].active = false;
                    gs.feedingsCount++;
                    AddCoins(gs, popups, 15, { f.pos.x, f.pos.y - 16.0f }, "Fed");

                    if (gs.feedingsCount % 5 == 0) {
                        FishType newType = speciesRotation[gs.nextFishSpeciesIdx % speciesRotation.size()];
                        std::string newName = fishNames[gs.nextFishSpeciesIdx % 5];
                        gs.nextFishSpeciesIdx++;
                        Vector2 spawnPos = RandomAquariumSpot(gs.screenWidth);
                        tankFish.push_back({
                            spawnPos, { 1.4f, 0.3f }, RandomAquariumSpot(gs.screenWidth),
                            0.0f, 0.0f, 10.5f, (float)tankFish.size(), newType, newName, SugarAccessory::NONE, "", 0.0f
                        });
                        SpawnPopup(popups, { spawnPos.x, spawnPos.y - 24.0f }, "5 Feedings! New Fish: " + newName, LIME);
                    }
                }
            } else {
                if (f.aiTimer <= 0.0f || hypotf(f.target.x - f.pos.x, f.target.y - f.pos.y) < 35.0f) {
                    int sector = (int)((i + (rand() % 5)) % 5);
                    float secMinX = 80.0f + sector * ((gs.screenWidth - 160.0f) / 5.0f);
                    float tx = secMinX + (float)(rand() % 150);
                    float ty = 130.0f + (float)(rand() % 410);
                    f.target = { tx, ty };
                    f.aiTimer = 2.5f;
                }
                float dx = f.target.x - f.pos.x;
                float dy = f.target.y - f.pos.y;
                float len = hypotf(dx, dy);
                if (len > 2.0f) {
                    f.vel.x += ((dx / len) * 1.55f - f.vel.x) * 0.045f;
                    f.vel.y += ((dy / len) * 1.25f - f.vel.y) * 0.045f;
                }
            }

            f.pos.x += f.vel.x;
            f.pos.y += f.vel.y;
            float maxFishY = SandHeightAt(f.pos.x, gs.screenWidth) - 24.0f;
            if (f.pos.x < 55.0f || f.pos.x > (float)gs.screenWidth - 55.0f) f.vel.x *= -1.0f;
            if (f.pos.y < 115.0f) f.vel.y = fabsf(f.vel.y);
            if (f.pos.y > maxFishY) f.vel.y = -fabsf(f.vel.y);
            f.heading = LerpAngle(f.heading, atan2f(f.vel.y, f.vel.x), 0.14f);
        }

        for (auto& fp : foods) {
            if (fp.active) {
                float sandY = SandHeightAt(fp.pos.x, gs.screenWidth) - 6.0f;
                if (fp.pos.y < sandY) {
                    fp.vy = std::min(1.5f, fp.vy + 1.4f * dt);
                    fp.pos.y += fp.vy;
                }
            }
        }

        if (gs.insideCastle) {
            sugarFish.phase += dt * 6.0f;
            sugarFish.aiTimer -= dt;
            if (sugarFish.speechTimer > 0.0f) {
                sugarFish.speechTimer -= dt;
                if (sugarFish.speechTimer <= 0.0f) sugarFish.speech = "";
            }
            if (sugarFish.aiTimer <= 0.0f || hypotf(sugarFish.target.x - sugarFish.pos.x, sugarFish.target.y - sugarFish.pos.y) < 25.0f) {
                sugarFish.target = { 360.0f + (float)(rand() % 380), 260.0f + (float)(rand() % 230) };
                sugarFish.aiTimer = 2.0f;
            }
            float dx = sugarFish.target.x - sugarFish.pos.x;
            float dy = sugarFish.target.y - sugarFish.pos.y;
            float len = hypotf(dx, dy);
            if (len > 1.5f) {
                sugarFish.vel.x += ((dx / len) * 1.4f - sugarFish.vel.x) * 0.05f;
                sugarFish.vel.y += ((dy / len) * 1.1f - sugarFish.vel.y) * 0.05f;
            }
            sugarFish.pos.x += sugarFish.vel.x;
            sugarFish.pos.y += sugarFish.vel.y;
            sugarFish.heading = LerpAngle(sugarFish.heading, atan2f(sugarFish.vel.y, sugarFish.vel.x), 0.12f);
        }

        if (crab.flash > 0.0f) crab.flash -= dt;
        if (!crab.active) {
            crab.respawnTimer += dt;
            if (crab.respawnTimer >= 7.0f) {
                crab.active = true;
                crab.hp = 3;
                crab.maxHp = 3;
                crab.respawnTimer = 0.0f;
                crab.pos = { 120.0f, SandHeightAt(120.0f, gs.screenWidth) - 12.0f };
                crab.vx = 1.6f;
            }
        } else {
            crab.pos.x += crab.vx;
            crab.pos.y = SandHeightAt(crab.pos.x, gs.screenWidth) - 12.0f;
            if (crab.pos.x < 70.0f || crab.pos.x > (float)gs.screenWidth - 70.0f) crab.vx *= -1.0f;
        }

        if (shark.flash > 0.0f) shark.flash -= dt;
        if (!shark.active) {
            shark.respawnTimer += dt;
            if (shark.respawnTimer >= 9.0f) {
                shark.active = true;
                shark.hp = 10;
                shark.maxHp = 10;
                shark.respawnTimer = 0.0f;
                shark.pos = { 90.0f, 260.0f };
                shark.steerTarget = { 760.0f, 340.0f };
                shark.steerTimer = 2.2f;
            }
        } else {
            shark.phase += dt;
            shark.steerTimer -= dt;
            if (shark.steerTimer <= 0.0f || hypotf(shark.steerTarget.x - shark.pos.x, shark.steerTarget.y - shark.pos.y) < 40.0f) {
                shark.steerTarget = RandomAquariumSpot(gs.screenWidth);
                shark.steerTimer = 2.2f;
            }
            float dx = shark.steerTarget.x - shark.pos.x;
            float dy = shark.steerTarget.y - shark.pos.y;
            float len = hypotf(dx, dy);
            if (len > 1.0f) {
                shark.vel.x += ((dx / len) * 2.1f - shark.vel.x) * 0.035f;
                shark.vel.y += ((dy / len) * 1.65f - shark.vel.y) * 0.035f;
            }
            shark.pos.x += shark.vel.x;
            shark.pos.y += shark.vel.y;
            shark.heading = LerpAngle(shark.heading, atan2f(shark.vel.y, shark.vel.x), 0.1f);
        }

        if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
            gs.draggedMermaidIdx = -1;
        }

        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            Rectangle shopBtn = { (float)gs.screenWidth - 155, 15, 135, 42 };
            Rectangle exitBtn = { (float)gs.screenWidth - 310, 15, 145, 42 };
            bool handled = false;

            if (CheckCollisionPointRec(mouse, shopBtn)) {
                gs.shopOpen = !gs.shopOpen;
                handled = true;
            } else if (gs.insideCastle && CheckCollisionPointRec(mouse, exitBtn)) {
                gs.insideCastle = false;
                gs.shopOpen = false;
                gs.pendingFurniture = -1;
                handled = true;
            }

            if (!handled && gs.shopOpen) {
                handled = true;
                Rectangle bPink  = { 155, 156, 185, 36 };
                Rectangle bAqua  = { 350, 156, 150, 36 };
                Rectangle bCoral = { 510, 156, 150, 36 };
                Rectangle bLav   = { 670, 156, 155, 36 };
                Rectangle fShelf    = { 155, 228, 140, 34 };
                Rectangle fVanity   = { 305, 228, 140, 34 };
                Rectangle fCouch    = { 455, 228, 135, 34 };
                Rectangle fTeaTable = { 600, 228, 165, 34 };
                Rectangle fClam     = { 775, 228, 145, 34 };
                Rectangle rPink  = { 155, 300, 115, 34 };
                Rectangle rBlue  = { 278, 300, 115, 34 };
                Rectangle rGold  = { 401, 300, 115, 34 };
                Rectangle rPurp  = { 524, 300, 115, 34 };
                Rectangle bAlgae = { 655, 300, 145, 34 };
                Rectangle wBtn   = { 155, 374, 175, 36 };
                Rectangle t1Btn  = { 342, 374, 155, 36 };
                Rectangle t2Btn  = { 509, 374, 155, 36 };
                Rectangle t3Btn  = { 676, 374, 155, 36 };

                if (CheckCollisionPointRec(mouse, bPink) && gs.coins >= 180) {
                    gs.coins -= 180; gs.castleColor = CastleColor::PINK_ROYAL; gs.ownsPinkCastle = true; gs.hasCastleExterior = true; gs.shopOpen = false;
                    SpawnPopup(popups, { 540, 260 }, "Big Pink Castle Purchased!", PINK);
                } else if (CheckCollisionPointRec(mouse, bAqua) && gs.coins >= 90) {
                    gs.coins -= 90; gs.castleColor = CastleColor::AQUA_PEARL; gs.hasCastleExterior = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, bCoral) && gs.coins >= 80) {
                    gs.coins -= 80; gs.castleColor = CastleColor::CORAL_SUNSET; gs.hasCastleExterior = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, bLav) && gs.coins >= 75) {
                    gs.coins -= 75; gs.castleColor = CastleColor::LAVENDER_MIST; gs.hasCastleExterior = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, fShelf) && gs.coins >= 45) {
                    gs.coins -= 45; gs.pendingFurniture = 0; gs.insideCastle = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, fVanity) && gs.coins >= 50) {
                    gs.coins -= 50; gs.pendingFurniture = 1; gs.insideCastle = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, fCouch) && gs.coins >= 45) {
                    gs.coins -= 45; gs.pendingFurniture = 2; gs.insideCastle = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, fTeaTable) && gs.coins >= 40) {
                    gs.coins -= 40; gs.pendingFurniture = 3; gs.insideCastle = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, fClam) && gs.coins >= 35) {
                    gs.coins -= 35; gs.pendingFurniture = 4; gs.insideCastle = true; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, rPink) && gs.coins >= 15) {
                    gs.coins -= 15; gs.pendingOutsideProp = 0; gs.pendingRockColor = PINK; gs.insideCastle = false; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, rBlue) && gs.coins >= 15) {
                    gs.coins -= 15; gs.pendingOutsideProp = 0; gs.pendingRockColor = SKYBLUE; gs.insideCastle = false; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, rGold) && gs.coins >= 20) {
                    gs.coins -= 20; gs.pendingOutsideProp = 0; gs.pendingRockColor = GOLD; gs.insideCastle = false; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, rPurp) && gs.coins >= 15) {
                    gs.coins -= 15; gs.pendingOutsideProp = 0; gs.pendingRockColor = PURPLE; gs.insideCastle = false; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, bAlgae) && gs.coins >= 15) {
                    gs.coins -= 15; gs.pendingOutsideProp = 1; gs.insideCastle = false; gs.shopOpen = false;
                } else if (CheckCollisionPointRec(mouse, wBtn) && gs.coins >= 35) {
                    gs.coins -= 35; gs.hasWandUnlocked = true;
                    for (auto& mm : tankMermaids) mm.hasWand = true;
                    SpawnPopup(popups, { 540, 240 }, "Magic Wands Equipped!", GOLD);
                } else if (CheckCollisionPointRec(mouse, t1Btn) && gs.coins >= 30) {
                    gs.coins -= 30; gs.unlockedTiara = 1;
                    for (auto& mm : tankMermaids) mm.tiaraStyle = 1;
                } else if (CheckCollisionPointRec(mouse, t2Btn) && gs.coins >= 35) {
                    gs.coins -= 35; gs.unlockedTiara = 2;
                    for (auto& mm : tankMermaids) mm.tiaraStyle = 2;
                } else if (CheckCollisionPointRec(mouse, t3Btn) && gs.coins >= 50) {
                    gs.coins -= 50; gs.unlockedTiara = 3;
                    for (auto& mm : tankMermaids) mm.tiaraStyle = 3;
                }
            }

            if (!handled && !gs.shopOpen && mouse.y > 72.0f) {
                if (gs.insideCastle) {
                    if (gs.pendingFurniture != -1) {
                        float fx = std::max(210.0f, std::min(880.0f, mouse.x));
                        castleFurniture.push_back({ gs.pendingFurniture, { fx, 596.0f }, false });
                        gs.pendingFurniture = -1;
                        handled = true;
                    }

                    if (!handled) {
                        for (int i = 0; i < (int)tankMermaids.size(); i++) {
                            Mermaid& mm = tankMermaids[i];
                            if (mm.inCastle && CheckCollisionPointCircle(mouse, mm.pos, 52.0f * mm.scale)) {
                                gs.selectedMermaidIdx = i;
                                if (mm.doubleClickWindow > 0.0f) {
                                    gs.draggedMermaidIdx = i;
                                    gs.dragOffset = { mouse.x - mm.pos.x, mouse.y - mm.pos.y };
                                } else {
                                    mm.doubleClickWindow = 0.42f;
                                    mm.speech = "Double-click to drag me!";
                                    mm.speechTimer = 2.5f;
                                }
                                handled = true;
                                break;
                            }
                        }
                    }

                    if (!handled) {
                        for (auto& item : castleFurniture) {
                            if (item.kind == 0) {
                                Rectangle shelfBox = { item.pos.x - 56.0f, item.pos.y - 168.0f, 112.0f, 168.0f };
                                if (CheckCollisionPointRec(mouse, shelfBox)) {
                                    int pick = rand() % 3;
                                    if (pick == 0) {
                                        sugarFish.acc = SugarAccessory::FORK;
                                        gs.bookshelfItemFound = "Found a FORK on the bookshelf! Sugar wears it!";
                                    } else if (pick == 1) {
                                        sugarFish.acc = SugarAccessory::WAND;
                                        gs.bookshelfItemFound = "Found a WAND on the bookshelf! Sugar has a wand!";
                                    } else {
                                        sugarFish.acc = SugarAccessory::HAT;
                                        gs.bookshelfItemFound = "Found a HAT on the bookshelf! Sugar wears a hat!";
                                    }
                                    gs.bookshelfBannerTimer = 4.5f;
                                    sugarFish.speech = "Hi my name is Sugar";
                                    sugarFish.speechTimer = 5.0f;
                                    handled = true;
                                    break;
                                }
                            }
                        }
                    }

                    if (!handled && CheckCollisionPointCircle(mouse, sugarFish.pos, 26.0f)) {
                        sugarFish.speech = "Hi my name is Sugar";
                        sugarFish.speechTimer = 4.5f;
                        handled = true;
                    }

                    Rectangle leftWin = { 215.0f, 122.0f, 220.0f, 195.0f };
                    Rectangle rightWin = { 645.0f, 122.0f, 220.0f, 195.0f };
                    if (!handled && (CheckCollisionPointRec(mouse, leftWin) || CheckCollisionPointRec(mouse, rightWin))) {
                        SpawnPopup(popups, { mouse.x, mouse.y - 18.0f }, "Peeking outside: algae, little fish & sparkles!", SKYBLUE);
                        handled = true;
                    }
                } else {
                    if (gs.pendingOutsideProp != -1) {
                        float py = SandHeightAt(mouse.x, gs.screenWidth) - 4.0f;
                        outsideProps.push_back({ gs.pendingOutsideProp, { mouse.x, py }, gs.pendingRockColor, 1.0f });
                        gs.pendingOutsideProp = -1;
                        handled = true;
                    }

                    if (!handled) {
                        for (int i = 0; i < (int)tankMermaids.size(); i++) {
                            Mermaid& mm = tankMermaids[i];
                            if (!mm.inCastle && CheckCollisionPointCircle(mouse, mm.pos, 52.0f * mm.scale)) {
                                gs.selectedMermaidIdx = i;
                                if (mm.doubleClickWindow > 0.0f) {
                                    gs.draggedMermaidIdx = i;
                                    gs.dragOffset = { mouse.x - mm.pos.x, mouse.y - mm.pos.y };
                                    mm.speech = "Drag me onto the castle to teleport in!";
                                    mm.speechTimer = 2.5f;
                                } else {
                                    mm.doubleClickWindow = 0.42f;
                                    mm.speech = "Double-click & drag me!";
                                    mm.speechTimer = 2.5f;
                                }
                                handled = true;
                                break;
                            }
                        }
                    }

                    if (!handled && gs.hasCastleExterior) {
                        Rectangle doorBox = { gs.castlePos.x - 26.0f, gs.castlePos.y - 60.0f, 52.0f, 60.0f };
                        if (CheckCollisionPointRec(mouse, doorBox)) {
                            gs.insideCastle = true;
                            sugarFish.speech = "Hi my name is Sugar";
                            sugarFish.speechTimer = 5.0f;
                            handled = true;
                        }
                    }

                    if (!handled && shark.active && CheckCollisionPointCircle(mouse, shark.pos, 32.0f)) {
                        shark.hp--;
                        shark.flash = 0.15f;
                        if (shark.hp <= 0) {
                            shark.active = false;
                            AddXP(gs, popups, 200, { shark.pos.x, shark.pos.y - 26.0f });
                        } else {
                            SpawnPopup(popups, { shark.pos.x, shark.pos.y - 18.0f }, "Hit! (" + std::to_string(10 - shark.hp) + "/10)", WHITE);
                        }
                        handled = true;
                    }

                    if (!handled && crab.active && CheckCollisionPointCircle(mouse, crab.pos, 32.0f)) {
                        crab.hp--;
                        crab.flash = 0.15f;
                        crab.vx *= -1.0f;
                        if (crab.hp <= 0) {
                            crab.active = false;
                            AddCoins(gs, popups, 100, { crab.pos.x, crab.pos.y - 24.0f }, "Crab Defeated");
                        } else {
                            SpawnPopup(popups, { crab.pos.x, crab.pos.y - 18.0f }, "Crab Hit! (" + std::to_string(3 - crab.hp) + "/3)", YELLOW);
                        }
                        handled = true;
                    }

                    if (!handled) {
                        foods.push_back({ mouse, 0.5f, true });
                    }
                }
            }
        }

        BeginDrawing();

        if (gs.insideCastle) {
            ClearBackground({ 86, 48, 124, 255 });
            DrawRectangle(0, 594, gs.screenWidth, gs.screenHeight - 594, { 172, 118, 84, 255 });
            DrawLine(0, 594, gs.screenWidth, 594, { 245, 195, 225, 255 });

            DrawArchedCastleWindow({ 215.0f, 122.0f, 220.0f, 195.0f }, tankFish, outsideProps, now, 1);
            DrawArchedCastleWindow({ 645.0f, 122.0f, 220.0f, 195.0f }, tankFish, outsideProps, now, 2);

            for (const auto& item : castleFurniture) {
                DrawFurnitureItem(item, now);
            }

            for (int i = 0; i < (int)tankMermaids.size(); i++) {
                if (tankMermaids[i].inCastle) {
                    DrawMermaid(tankMermaids[i], now, gs.draggedMermaidIdx == i, gs.selectedMermaidIdx == i);
                }
            }

            DrawSmallFish(sugarFish, now);
            if (!sugarFish.speech.empty() && sugarFish.speechTimer > 0.0f) {
                int tw = MeasureText(sugarFish.speech.c_str(), 15);
                Rectangle sb = { sugarFish.pos.x - tw * 0.5f - 10.0f, sugarFish.pos.y - 44.0f, (float)tw + 20.0f, 26.0f };
                DrawRectangleRounded(sb, 0.35f, 8, WHITE);
                DrawText(sugarFish.speech.c_str(), (int)sb.x + 10, (int)sb.y + 6, 15, { 40, 20, 60, 255 });
            }

            if (gs.bookshelfBannerTimer > 0.0f && !gs.bookshelfItemFound.empty()) {
                DrawRectangleRounded({ 240, 86, 600, 32 }, 0.25f, 8, Fade({ 25, 15, 45, 255 }, 0.9f));
                DrawText(gs.bookshelfItemFound.c_str(), 258, 94, 15, GOLD);
            }
            if (gs.pendingFurniture != -1) {
                DrawText("Click along the castle floor to place furniture!", 340, 558, 17, YELLOW);
            }
        } else {
            ClearBackground({ 22, 112, 182, 255 });
            DrawCircle(250, 150, 210.0f, Fade({ 110, 245, 215, 255 }, 0.14f));
            DrawCircle(830, 180, 220.0f, Fade({ 135, 220, 255, 255 }, 0.14f));

            for (int x = 0; x < gs.screenWidth; x += 6) {
                float sy = SandHeightAt((float)x, gs.screenWidth);
                DrawRectangle(x, (int)sy, 7, gs.screenHeight - (int)sy, { 224, 194, 134, 255 });
            }
            DrawLine(0, 608, gs.screenWidth, 608, Fade({ 255, 240, 195, 255 }, 0.45f));

            for (const auto& pt : particles) {
                if (pt.kind == 0) {
                    DrawCircleLines((int)pt.pos.x, (int)pt.pos.y, pt.radius, Fade(WHITE, 0.65f));
                } else if (pt.kind == 1) {
                    DrawSparkleStar(pt.pos, pt.radius * 0.9f, Fade(WHITE, 0.7f));
                }
            }

            for (const auto& prop : outsideProps) {
                DrawOutsideProp(prop, now);
            }

            DrawCastleExterior(gs, now);

            for (const auto& fp : foods) {
                if (fp.active) DrawCircleV(fp.pos, 4.5f, { 150, 92, 42, 255 });
            }

            for (const auto& f : tankFish) {
                DrawSmallFish(f, now);
            }

            for (int i = 0; i < (int)tankMermaids.size(); i++) {
                if (!tankMermaids[i].inCastle) {
                    DrawMermaid(tankMermaids[i], now, gs.draggedMermaidIdx == i, gs.selectedMermaidIdx == i);
                }
            }

            DrawCrab(crab);
            DrawShark(shark);

            if (gs.pendingOutsideProp != -1) {
                DrawText("Click on the sand to place your item!", 370, 92, 18, YELLOW);
            }
        }

        for (const auto& pop : popups) {
            DrawText(pop.text.c_str(), (int)pop.pos.x, (int)pop.pos.y, 17, Fade(pop.color, std::min(1.0f, pop.life)));
        }

        DrawTopHud(gs, tankMermaids[0], (int)tankFish.size(), (int)tankMermaids.size(), now);
        DrawCatalogModal(gs);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}