#include "../shared/gamedata.h"

namespace
{
const Color kGlassFill = {16, 20, 26, 185};
const Color kAmber = {242, 170, 62, 255};
const Color kAmberBright = {255, 202, 104, 255};

std::string FitText(const char* text, int fontSize, float maxWidth)
{
    if (!text) return "";
    if (MeasureText(text, fontSize) <= maxWidth) return text;
    std::string fit = text;
    while (fit.size() > 1 && MeasureText((fit + "...").c_str(), fontSize) > maxWidth) fit.pop_back();
    return fit + "...";
}

void DrawBattleRatingBadge(float x, float y, float br, int fontSize = 10, float width = 34.0f, float height = 16.0f)
{
    Color col = GetBattleRatingColor(br);
    Rectangle badge = {x, y, width, height};
    DrawRectangleRounded(badge, 0.28f, 6, col);
    const char* text = TextFormat("%.1f", br);
    DrawText(text, static_cast<int>(x + width*0.5f - MeasureText(text, fontSize)*0.5f),
             static_cast<int>(y + (height - fontSize*1.25f)*0.5f), fontSize, Color{12, 16, 20, 255});
}

void DrawTooltipBox(int screenWidth, int screenHeight, Vector2 mouse, const char* name, float br,
                    Color accent, const char* subLine, const char* line1, const char* line2, const char* action)
{
    const float boxW = 318.0f;
    const float boxH = 146.0f;
    float x = mouse.x + 20.0f;
    float y = mouse.y + 20.0f;
    if (x + boxW > screenWidth - 8.0f) x = mouse.x - boxW - 20.0f;
    if (y + boxH > screenHeight - 8.0f) y = mouse.y - boxH - 20.0f;
    x = std::clamp(x, 8.0f, std::max(8.0f, static_cast<float>(screenWidth) - boxW - 8.0f));
    y = std::clamp(y, 8.0f, std::max(8.0f, static_cast<float>(screenHeight) - boxH - 8.0f));
    Rectangle box = {x, y, boxW, boxH};
    DrawRectangleRounded({x + 3.0f, y + 5.0f, boxW, boxH}, 0.07f, 8, {0, 0, 0, 130});
    DrawRectangleRounded(box, 0.07f, 8, Color{13, 17, 23, 246});
    DrawRectangleRoundedLinesEx(box, 0.07f, 8, 1.0f, accent);
    DrawRectangleRounded({x + 1.0f, y + 1.0f, 4.0f, boxH - 2.0f}, 0.5f, 6, accent);
    int tx = static_cast<int>(x) + 16;
    std::string title = FitText(name, 17, boxW - 92.0f);
    DrawText(title.c_str(), tx, static_cast<int>(y) + 12, 17, RAYWHITE);
    Rectangle badge = {x + boxW - 62.0f, y + 11.0f, 48.0f, 21.0f};
    Color brCol = GetBattleRatingColor(br);
    DrawRectangleRounded(badge, 0.25f, 6, brCol);
    const char* brText = TextFormat("%.1f", br);
    DrawText(brText, static_cast<int>(badge.x + badge.width*0.5f - MeasureText(brText, 12)*0.5f),
             static_cast<int>(badge.y) + 4, 12, Color{12, 16, 20, 255});
    DrawText(FitText(subLine, 12, boxW - 32.0f).c_str(), tx, static_cast<int>(y) + 38, 12, accent);
    DrawText(FitText(line1, 12, boxW - 32.0f).c_str(), tx, static_cast<int>(y) + 60, 12, Color{210, 220, 228, 238});
    DrawText(FitText(line2, 12, boxW - 32.0f).c_str(), tx, static_cast<int>(y) + 80, 12, Color{184, 196, 208, 230});
    DrawLine(static_cast<int>(x) + 14, static_cast<int>(y) + 102, static_cast<int>(x + boxW) - 14, static_cast<int>(y) + 102,
             Color{255, 255, 255, 30});
    DrawText(FitText(action, 12, boxW - 32.0f).c_str(), tx, static_cast<int>(y) + 114, 12, kAmberBright);
}

void DrawAircraftSilhouette(Rectangle r, const AircraftSpec& spec, Color color)
{
    float cx = r.x + r.width*0.5f;
    float cy = r.y + r.height*0.5f;
    float L = std::min(r.width*0.94f, 60.0f);
    float halfH = std::min(r.height*0.46f, 11.0f);
    float tail = cx - L*0.42f;
    float nose = cx + L*0.44f;
    DrawRectangleRounded({tail, cy - halfH*0.17f, L*0.84f, halfH*0.34f}, 0.5f, 6, color);
    DrawTriangle({nose, cy}, {cx + L*0.28f, cy - halfH*0.22f}, {cx + L*0.28f, cy + halfH*0.22f}, color);
    float rootX = cx + L*0.11f;
    float tipX = cx - L*0.02f;
    WingPlanform planform = spec.planform;
    if (planform == WingPlanform::Delta)
    {
        float backX = cx - L*0.28f;
        DrawTriangle({rootX, cy}, {backX, cy - halfH}, {backX, cy}, color);
        DrawTriangle({rootX, cy}, {backX, cy}, {backX, cy + halfH}, color);
    }
    else if (planform == WingPlanform::Swept)
    {
        float sweep = L*0.16f;
        DrawTriangle({rootX, cy}, {tipX - sweep, cy - halfH}, {tipX - sweep, cy - halfH*0.62f}, color);
        DrawTriangle({rootX, cy}, {tipX - sweep, cy - halfH*0.62f}, {tipX, cy}, color);
        DrawTriangle({rootX, cy}, {tipX - sweep, cy + halfH*0.62f}, {tipX - sweep, cy + halfH}, color);
        DrawTriangle({rootX, cy}, {tipX, cy}, {tipX - sweep, cy + halfH*0.62f}, color);
    }
    else if (planform == WingPlanform::Elliptical)
    {
        for (int s = -1; s <= 1; s += 2)
        {
            float sgn = static_cast<float>(s);
            DrawRectangleRounded({rootX - L*0.20f, cy + (s < 0 ? -halfH : 0.0f), L*0.20f, halfH}, 0.65f, 6, color);
            DrawTriangle({rootX, cy}, {rootX + L*0.10f, cy + sgn*halfH*0.85f}, {rootX - L*0.10f, cy + sgn*halfH*0.85f}, color);
        }
    }
    else
    {
        float wingEnd = cx - L*0.06f;
        DrawTriangle({rootX, cy}, {wingEnd, cy - halfH}, {wingEnd, cy - halfH*0.45f}, color);
        DrawTriangle({rootX, cy}, {wingEnd, cy - halfH*0.45f}, {rootX - L*0.14f, cy}, color);
        DrawTriangle({rootX, cy}, {rootX - L*0.14f, cy}, {wingEnd, cy + halfH*0.45f}, color);
        DrawTriangle({rootX, cy}, {wingEnd, cy + halfH*0.45f}, {wingEnd, cy + halfH}, color);
    }
    float tailRoot = cx - L*0.36f;
    float tailTip = cx - L*0.45f;
    DrawTriangle({tailRoot, cy}, {tailTip, cy - halfH*0.46f}, {tailTip, cy}, color);
    DrawTriangle({tailRoot, cy}, {tailTip, cy}, {tailTip, cy + halfH*0.46f}, color);
    if (spec.propulsion == PropulsionType::Jet && spec.tier >= 7)
        DrawCircleV({cx - L*0.15f, cy}, halfH*0.15f, Color{color.r, color.g, color.b, static_cast<unsigned char>(color.a*0.75f)});
}

void DrawTankSilhouette(Rectangle r, const TankSpec& spec, Color color)
{
    float w = std::min(r.width, 64.0f);
    float h = std::min(r.height, 26.0f);
    float x = r.x + (r.width - w)*0.5f;
    float y = r.y + (r.height - h)*0.5f;
    Color track = {static_cast<unsigned char>(color.r*0.55f), static_cast<unsigned char>(color.g*0.55f),
                   static_cast<unsigned char>(color.b*0.55f), color.a};
    DrawRectangleRounded({x, y + h*0.38f, w, h*0.30f}, 0.18f, 5, color);
    DrawTriangle({x + w*0.80f, y + h*0.38f}, {x + w, y + h*0.56f}, {x + w*0.80f, y + h*0.68f}, color);
    float turW = w*(spec.gun.penetration > 160.0f ? 0.40f : 0.34f);
    float turX = x + w*0.20f;
    DrawRectangleRounded({turX, y + h*0.12f, turW, h*0.29f}, 0.45f, 5, color);
    float barrelY = y + h*0.22f;
    float barrelX = turX + turW*0.85f;
    float barrelLen = w*0.42f;
    DrawRectangleRounded({barrelX, barrelY, barrelLen, std::max(1.5f, h*0.075f)}, 0.5f, 4, color);
    DrawRectangleRounded({x, y + h*0.66f, w, h*0.24f}, 0.5f, 6, track);
    for (int i = 0; i < 5; ++i)
        DrawCircleV({x + w*(0.12f + i*0.19f), y + h*0.78f}, h*0.075f,
                    Color{color.r, color.g, color.b, static_cast<unsigned char>(color.a*0.65f)});
}

void DrawCardFrame(Rectangle rect, bool unlocked, bool selected, bool hovered, bool researchable, bool premium, Color accent)
{
    Color fill;
    if (premium)
        fill = unlocked ? Color{44, 22, 27, 190} : (hovered ? Color{36, 20, 24, 210} : Color{24, 15, 19, 178});
    else
        fill = unlocked ? Color{20, 34, 50, 188} : (hovered ? Color{26, 34, 46, 208} : kGlassFill);
    DrawRectangleRounded(rect, 0.10f, 8, fill);
    Color border;
    if (selected) border = Color{245, 190, 80, 255};
    else if (premium) border = Color{206, 72, 84, 215};
    else if (unlocked) border = accent;
    else if (researchable) border = Color{78, 118, 168, 205};
    else border = Color{64, 76, 92, 170};
    DrawRectangleRoundedLinesEx(rect, 0.10f, 8, selected ? 1.8f : 1.0f, border);
    if (selected)
        DrawRectangleRoundedLinesEx({rect.x - 2.0f, rect.y - 2.0f, rect.width + 4.0f, rect.height + 4.0f},
                                    0.10f, 8, 1.0f, Color{245, 190, 80, 190});
    else if (hovered)
        DrawRectangleRoundedLinesEx(rect, 0.10f, 8, 1.3f, Color{220, 230, 244, 230});
}

void DrawCostRow(float x, float y, const char* text, int iconKind, Color textColor)
{
    float tx = x;
    if (iconKind == 1)
    {
        DrawThunderMetalIcon(x, y - 1.0f, 15.0f);
        tx += 19.0f;
    }
    else if (iconKind == 2)
    {
        DrawRedDiamondIcon(x, y - 1.0f, 15.0f);
        tx += 19.0f;
    }
    DrawText(text, static_cast<int>(tx), static_cast<int>(y), 11, textColor);
}

void DrawPreviewToggle(int screenWidth, bool previewMode)
{
    Vector2 mouse = GetMousePosition();
    Rectangle toggle = GetPreviewToggleRect(screenWidth);
    bool hover = CheckCollisionPointRec(mouse, toggle);
    DrawRectangleRounded(toggle, 0.25f, 8, previewMode ? Color{74, 50, 20, 235}
                                                       : (hover ? Color{36, 46, 58, 235} : Color{16, 20, 26, 200}));
    DrawRectangleRoundedLinesEx(toggle, 0.25f, 8, previewMode ? 1.8f : 1.0f,
                                previewMode ? kAmberBright : (hover ? kAmber : Color{96, 112, 130, 190}));
    float ex = toggle.x + toggle.width*0.5f;
    float ey = toggle.y + toggle.height*0.5f;
    DrawEllipse(static_cast<int>(ex), static_cast<int>(ey), 9.0f, 5.5f, previewMode ? Color{255, 228, 176, 240} : Color{205, 220, 236, 230});
    DrawEllipse(static_cast<int>(ex), static_cast<int>(ey), 6.2f, 3.6f, Color{20, 26, 34, 255});
    DrawCircleV({ex, ey}, 2.2f, previewMode ? Color{255, 194, 96, 255} : Color{130, 205, 240, 255});
    DrawCircleV({ex - 0.8f, ey - 0.8f}, 0.8f, Color{240, 250, 255, 255});
    if (hover && !previewMode)
    {
        const char* tip = "PREVIEW MODE";
        Rectangle tipRect = {toggle.x - MeasureText(tip, 10) - 22.0f, toggle.y + 7.0f,
                             static_cast<float>(MeasureText(tip, 10)) + 16.0f, 22.0f};
        DrawRectangleRounded(tipRect, 0.3f, 6, Color{10, 14, 20, 232});
        DrawRectangleRoundedLinesEx(tipRect, 0.3f, 6, 1.0f, kAmber);
        DrawText(tip, static_cast<int>(tipRect.x) + 8, static_cast<int>(tipRect.y) + 5, 10, RAYWHITE);
    }
}

void DrawPreviewModeOverlay(int screenWidth, int screenHeight, const char* name, float br)
{
    Rectangle plate = {16.0f, 16.0f, 320.0f, 46.0f};
    DrawGlassPanel(plate, 0.16f, Color{96, 112, 130, 180});
    DrawText(FitText(name, 15, 230.0f).c_str(), 30, 26, 15, RAYWHITE);
    DrawBattleRatingBadge(plate.x + plate.width - 48.0f, plate.y + 14.0f, br, 10);
    const char* hint = "PREVIEW MODE  -  DRAG TO ORBIT  -  WHEEL TO ZOOM  -  ESC OR EYE TO EXIT";
    int hw = MeasureText(hint, 13);
    Rectangle bar = {screenWidth*0.5f - hw*0.5f - 20.0f, static_cast<float>(screenHeight) - 48.0f, hw + 40.0f, 32.0f};
    DrawGlassPanel(bar, 0.5f, Color{150, 120, 70, 190});
    DrawText(hint, static_cast<int>(bar.x) + 20, static_cast<int>(bar.y) + 9, 13, Color{238, 226, 200, 240});
    DrawPreviewToggle(screenWidth, true);
    DrawText("LIVE HANGAR PREVIEW", 18, 68, 10, Color{200, 212, 224, 190});
}

void DrawTopBar(int screenWidth, int screenHeight, int activeNation, bool armourMode, int thunderMetal, bool startEnabled)
{
    Vector2 mouse = GetMousePosition();
    DrawRectangle(0, 0, screenWidth, 64, Color{16, 20, 26, 205});
    DrawLine(0, 64, screenWidth, 64, Color{86, 100, 118, 130});
    static const char* shortNations[4] = {"BRITAIN", "USA", "USSR", "AXIS"};
    for (int nation = 0; nation < 4; ++nation)
    {
        Rectangle tab = GetTechNationTabRect(nation, screenWidth);
        bool active = nation == activeNation;
        bool hover = CheckCollisionPointRec(mouse, tab);
        Color nationCol = GetNationInterfaceColor(static_cast<Nation>(nation));
        Color fill = active ? Color{30, 40, 52, 235} : (hover ? Color{26, 34, 44, 225} : Color{16, 20, 26, kGlassFill.a});
        DrawRectangleRounded(tab, 0.16f, 6, fill);
        DrawRectangleRoundedLinesEx(tab, 0.16f, 6, active ? 1.6f : 1.0f, active ? nationCol : Color{74, 88, 104, 170});
        if (active) DrawRectangleRounded({tab.x + 8.0f, tab.y + tab.height - 5.0f, tab.width - 16.0f, 3.0f}, 0.5f, 4, nationCol);
        const char* label = shortNations[nation];
        DrawText(label, static_cast<int>(tab.x + tab.width*0.5f - MeasureText(label, 11)*0.5f),
                 static_cast<int>(tab.y + 14.0f), 11, active ? RAYWHITE : Color{176, 186, 198, 230});
    }
    for (int tab = 0; tab < 2; ++tab)
    {
        Rectangle rect = GetTechTypeTabRect(tab, screenWidth);
        bool active = (tab == 1) == armourMode;
        bool hover = CheckCollisionPointRec(mouse, rect);
        if (active)
        {
            DrawRectangleRounded(rect, 0.16f, 6, {86, 58, 22, 235});
            DrawRectangleRoundedLinesEx(rect, 0.16f, 6, 1.6f, kAmber);
        }
        else
        {
            DrawRectangleRounded(rect, 0.16f, 6, hover ? Color{26, 34, 44, 225} : Color{16, 20, 26, kGlassFill.a});
            DrawRectangleRoundedLinesEx(rect, 0.16f, 6, 1.0f, {74, 88, 104, 170});
        }
        const char* label = tab == 0 ? "AIR" : "GROUND";
        int fs = tab == 0 ? 12 : 10;
        DrawText(label, static_cast<int>(rect.x + rect.width*0.5f - MeasureText(label, fs)*0.5f),
                 static_cast<int>(rect.y + (tab == 0 ? 13.0f : 15.0f)), fs,
                 active ? Color{255, 235, 200, 255} : Color{176, 186, 198, 230});
    }
    Rectangle battle = GetStartButtonRect(screenWidth, screenHeight);
    bool battleHover = CheckCollisionPointRec(mouse, battle) && startEnabled;
    Color topCol = startEnabled ? (battleHover ? Color{255, 190, 76, 255} : Color{232, 142, 42, 255}) : Color{62, 66, 70, 235};
    Color bottomCol = startEnabled ? (battleHover ? Color{236, 132, 34, 255} : Color{188, 96, 24, 255}) : Color{44, 48, 54, 235};
    DrawRectangleRounded({battle.x, battle.y, battle.width, battle.height}, 0.16f, 8, bottomCol);
    DrawRectangleRounded({battle.x + 2.0f, battle.y + 2.0f, battle.width - 4.0f, battle.height*0.48f}, 0.16f, 8, topCol);
    DrawRectangleRoundedLinesEx(battle, 0.16f, 8, 1.4f, startEnabled ? Color{255, 214, 130, 235} : Color{96, 100, 108, 200});
    const char* battleText = "TO BATTLE!";
    int btW = MeasureText(battleText, 20);
    DrawText(battleText, static_cast<int>(battle.x + battle.width*0.5f - btW*0.5f) + 1,
             static_cast<int>(battle.y + battle.height*0.5f - 11.0f) + 1, 20, Color{50, 24, 4, 180});
    DrawText(battleText, static_cast<int>(battle.x + battle.width*0.5f - btW*0.5f),
             static_cast<int>(battle.y + battle.height*0.5f - 11.0f), 20,
             startEnabled ? Color{38, 20, 4, 255} : Color{140, 144, 150, 255});

    float rdX = static_cast<float>(screenWidth) - 56.0f - 112.0f;
    float tmX = rdX - 8.0f - 156.0f;
    Rectangle tmPanel = {tmX, 14.0f, 156.0f, 36.0f};
    Rectangle rdPanel = {rdX, 14.0f, 112.0f, 36.0f};
    DrawRectangleRounded(tmPanel, 0.5f, 8, Color{16, 20, 26, 200});
    DrawRectangleRoundedLinesEx(tmPanel, 0.5f, 8, 1.0f, {108, 142, 176, 190});
    DrawThunderMetalIcon(tmPanel.x + 9.0f, tmPanel.y + 7.0f, 22.0f);
    DrawText(TextFormat("%d", thunderMetal), static_cast<int>(tmPanel.x) + 38,
             static_cast<int>(tmPanel.y) + 8, 17, Color{214, 232, 246, 255});
    DrawRectangleRounded(rdPanel, 0.5f, 8, Color{16, 20, 26, 200});
    DrawRectangleRoundedLinesEx(rdPanel, 0.5f, 8, 1.0f, {186, 62, 78, 190});
    DrawRedDiamondIcon(rdPanel.x + 8.0f, rdPanel.y + 6.0f, 24.0f);
    DrawText(TextFormat("%d", g_redDiamonds), static_cast<int>(rdPanel.x) + 38,
             static_cast<int>(rdPanel.y) + 8, 17, Color{255, 176, 186, 255});
    DrawPreviewToggle(screenWidth, false);
}

void DrawCrewLineupBar(int screenWidth, int screenHeight, const char* vehicleName, float br, Color nationColor,
                       bool unlocked, bool armourMode)
{
    float barH = 74.0f;
    float barY = static_cast<float>(screenHeight) - barH;
    DrawRectangle(0, static_cast<int>(barY), screenWidth, static_cast<int>(barH), Color{16, 20, 26, 205});
    DrawLine(0, static_cast<int>(barY), screenWidth, static_cast<int>(barY), Color{86, 100, 118, 130});
    DrawText("CREW LINEUP", 16, static_cast<int>(barY) + 10, 12, kAmber);
    DrawText("5 SLOTS", 16, static_cast<int>(barY) + 28, 10, Color{140, 152, 166, 220});
    float hintW = 196.0f;
    float avail = static_cast<float>(screenWidth) - 150.0f - 16.0f - hintW - 16.0f - 4*8.0f;
    float slotW = std::clamp(avail/5.0f, 108.0f, 190.0f);
    float slotH = 50.0f;
    float slotY = barY + 12.0f;
    for (int slot = 0; slot < 5; ++slot)
    {
        Rectangle r = {150.0f + slot*(slotW + 8.0f), slotY, slotW, slotH};
        if (slot == 0)
        {
            DrawRectangleRounded(r, 0.14f, 8, Color{20, 28, 38, 225});
            DrawRectangleRoundedLinesEx(r, 0.14f, 8, 1.4f, nationColor);
            DrawRectangleRounded({r.x + 2.0f, r.y + 2.0f, 4.0f, r.height - 4.0f}, 0.5f, 4, nationColor);
            DrawText(FitText(vehicleName, 12, slotW - 66.0f).c_str(), static_cast<int>(r.x) + 12,
                     static_cast<int>(r.y) + 8, 12, unlocked ? RAYWHITE : Color{176, 186, 198, 255});
            DrawText(armourMode ? "GROUND CREW" : "AIR CREW", static_cast<int>(r.x) + 12,
                     static_cast<int>(r.y) + 26, 10, Color{142, 156, 172, 230});
            DrawBattleRatingBadge(r.x + r.width - 42.0f, r.y + 8.0f, br, 9, 34.0f, 15.0f);
            const char* state = unlocked ? "READY" : "LOCKED";
            DrawText(state, static_cast<int>(r.x + r.width) - MeasureText(state, 9) - 8,
                     static_cast<int>(r.y + r.height) - 15, 9,
                     unlocked ? Color{116, 224, 140, 255} : Color{150, 132, 112, 230});
        }
        else
        {
            DrawRectangleRounded(r, 0.14f, 8, Color{16, 20, 26, 165});
            DrawRectangleRoundedLinesEx(r, 0.14f, 8, 1.0f, Color{66, 78, 94, 155});
            const char* plus = "+";
            DrawText(plus, static_cast<int>(r.x + r.width*0.5f - MeasureText(plus, 18)*0.5f),
                     static_cast<int>(r.y) + 9, 18, Color{86, 100, 116, 220});
            const char* empty = "EMPTY SLOT";
            DrawText(empty, static_cast<int>(r.x + r.width*0.5f - MeasureText(empty, 9)*0.5f),
                     static_cast<int>(r.y) + 32, 9, Color{100, 114, 130, 210});
        }
    }
    int hx = screenWidth - 16;
    DrawText("R  RESEARCH", hx - MeasureText("R  RESEARCH", 10), static_cast<int>(barY) + 20, 10, Color{176, 188, 200, 230});
    DrawText("ENTER  DEPLOY", hx - MeasureText("ENTER  DEPLOY", 10), static_cast<int>(barY) + 37, 10, Color{176, 188, 200, 230});
}
} // namespace

float GetAircraftBattleRating(int specIndex)
{
    const AircraftSpec& spec = GetAircraftSpec(std::clamp(specIndex, 0, kAircraftSpecCount - 1));
    float br = 1.0f + (spec.tier - 1)*0.45f
        + (spec.firepowerFactor - 1.2f)*0.35f
        + (spec.speedFactor - 1.4f)*0.18f
        + (spec.toughnessFactor - 1.0f)*0.12f;
    if (spec.armament.missileCount > 0) br += 0.3f;
    br = std::clamp(br, 1.0f, 10.0f);
    return roundf(br*10.0f)/10.0f;
}

float GetTankBattleRating(int specIndex)
{
    const TankSpec& spec = GetTankSpec(std::clamp(specIndex, 0, kTankSpecCount - 1));
    float br = 1.0f + (spec.tier - 1)*0.42f
        + (spec.gun.penetration/300.0f)*0.55f
        + (spec.armor.hullFront/300.0f)*0.45f
        + (spec.maxSpeed/40.0f)*0.12f;
    br = std::clamp(br, 1.0f, 10.0f);
    return roundf(br*10.0f)/10.0f;
}

Color GetBattleRatingColor(float br)
{
    if (br < 2.0f) return Color{104, 202, 124, 255};
    if (br < 3.3f) return Color{172, 214, 92, 255};
    if (br < 4.7f) return Color{240, 196, 78, 255};
    if (br < 6.0f) return Color{240, 146, 62, 255};
    if (br < 7.5f) return Color{226, 88, 76, 255};
    if (br < 9.0f) return Color{206, 78, 196, 255};
    return Color{236, 96, 150, 255};
}

void DrawGlassPanel(Rectangle rect, float roundness, Color border)
{
    DrawRectangleRounded(rect, roundness, 8, kGlassFill);
    DrawRectangleRoundedLinesEx(rect, roundness, 8, 1.0f, border);
}

void DrawThunderMetalIcon(float x, float y, float size)
{
    float cx = x + size*0.5f;
    float cy = y + size*0.5f;
    DrawPoly({cx, cy}, 8, size*0.47f, 22.5f, Color{112, 146, 180, 255});
    DrawPoly({cx, cy}, 8, size*0.35f, 22.5f, Color{190, 216, 238, 255});
    DrawPoly({cx - size*0.05f, cy - size*0.07f}, 8, size*0.21f, 22.5f, Color{232, 244, 252, 235});
    DrawCircleV({cx, cy}, size*0.115f, Color{22, 34, 48, 255});
    DrawLineEx({cx - size*0.38f, cy - size*0.10f}, {cx - size*0.22f, cy - size*0.30f}, std::max(1.0f, size*0.05f),
               Color{244, 251, 255, 220});
}

void DrawRedDiamondIcon(float x, float y, float size)
{
    float cx = x + size*0.5f;
    float top = y + size*0.04f;
    float bottom = y + size*0.96f;
    float midY = y + size*0.50f;
    float left = x + size*0.07f;
    float right = x + size*0.93f;
    DrawCircleGradient({cx, midY}, size*0.62f, Color{255, 70, 90, 72}, Color{255, 70, 90, 0});
    Vector2 pTop = {cx, top};
    Vector2 pRight = {right, midY};
    Vector2 pBottom = {cx, bottom};
    Vector2 pLeft = {left, midY};
    Vector2 pCenter = {cx, midY};
    DrawTriangle(pTop, pLeft, pCenter, Color{255, 142, 152, 255});
    DrawTriangle(pTop, pCenter, pRight, Color{228, 62, 84, 255});
    DrawTriangle(pLeft, pBottom, pCenter, Color{176, 30, 54, 255});
    DrawTriangle(pCenter, pBottom, pRight, Color{122, 16, 36, 255});
    DrawLineEx(pTop, pRight, 1.1f, Color{255, 184, 192, 220});
    DrawLineEx(pTop, pLeft, 1.1f, Color{255, 220, 224, 235});
    DrawLineEx(pLeft, pBottom, 1.1f, Color{196, 48, 68, 220});
    DrawLineEx(pBottom, pRight, 1.1f, Color{150, 28, 48, 220});
    DrawLineEx(pTop, pBottom, 0.9f, Color{255, 170, 180, 110});
    DrawCircleV({cx - size*0.12f, y + size*0.25f}, std::max(0.8f, size*0.045f), Color{255, 238, 240, 230});
}

float GetTechTreeTop(int screenHeight)
{
    (void)screenHeight;
    return 78.0f;
}

float GetTechTreeViewportBottom(int screenHeight)
{
    return static_cast<float>(screenHeight) - 86.0f;
}

float GetTechTreeWidth(int screenWidth)
{
    return screenWidth*0.655f;
}

Rectangle GetTechSidebarRect(int screenWidth, int screenHeight)
{
    float x = GetTechTreeWidth(screenWidth) + 12.0f;
    float top = GetTechTreeTop(screenHeight);
    return {x, top, screenWidth - x - 14.0f, GetTechTreeViewportBottom(screenHeight) - top};
}

float GetTechNodeStep(int screenHeight)
{
    return std::max(76.0f, screenHeight*0.092f);
}

float GetTechNodeHeight(int screenHeight)
{
    return GetTechNodeStep(screenHeight) - 9.0f;
}

float GetTechTreeMaxScroll(int screenWidth, int screenHeight)
{
    (void)screenWidth;
    float viewportHeight = GetTechTreeViewportBottom(screenHeight) - GetTechTreeTop(screenHeight);
    float contentHeight = 8.6f*GetTechNodeStep(screenHeight);
    return std::max(0.0f, contentHeight - viewportHeight + 8.0f);
}

float GetPremiumStripWidth(int screenWidth)
{
    return std::max(128.0f, screenWidth*0.088f);
}

Rectangle GetCustomNodeRect(int customIndex, int screenWidth, int screenHeight, float scroll)
{
    float stripW = GetPremiumStripWidth(screenWidth);
    float stripX = GetTechTreeWidth(screenWidth) - stripW - 4.0f;
    float top = GetTechTreeTop(screenHeight);
    float cardHeight = 70.0f;
    float spacing = 8.0f;
    return {
        stripX + 4.0f,
        top + 28.0f + customIndex*(cardHeight + spacing) - scroll,
        stripW - 8.0f,
        cardHeight
    };
}

Rectangle GetPreviewToggleRect(int screenWidth)
{
    return {static_cast<float>(screenWidth) - 48.0f, 16.0f, 34.0f, 34.0f};
}

Rectangle GetTechNationTabRect(int nation, int screenWidth)
{
    (void)screenWidth;
    return {14.0f + nation*82.0f, 12.0f, 78.0f, 40.0f};
}

Rectangle GetTechTypeTabRect(int tab, int screenWidth)
{
    (void)screenWidth;
    return {14.0f + 4*82.0f + 10.0f + tab*68.0f, 12.0f, 64.0f, 40.0f};
}

Rectangle GetTankPremiumRect(int premiumIndex, int screenWidth, int screenHeight, float scroll)
{
    float stripW = GetPremiumStripWidth(screenWidth);
    float stripX = GetTechTreeWidth(screenWidth) - stripW - 4.0f;
    float top = GetTechTreeTop(screenHeight);
    return {
        stripX + 4.0f,
        top + 28.0f + premiumIndex*78.0f - scroll,
        stripW - 8.0f,
        70.0f
    };
}

Rectangle GetTankMultiplayerButtonRect(int screenWidth, int screenHeight)
{
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);
    return {sidebar.x + 18.0f, static_cast<float>(screenHeight) - 132.0f, sidebar.width - 36.0f, 42.0f};
}

Rectangle GetNationCardRect(int nation, int screenWidth, int screenHeight)
{
    float marginX = std::max(30.0f, screenWidth*0.045f);
    float gutter = std::max(16.0f, screenWidth*0.018f);
    float cardWidth = (screenWidth - marginX*2.0f - gutter*3.0f)/4.0f;
    float cardHeight = std::min(430.0f, screenHeight*0.52f);
    float top = screenHeight*0.5f - cardHeight*0.5f + 20.0f;
    return {marginX + nation*(cardWidth + gutter), top, cardWidth, cardHeight};
}

int GetTankNodeLane(int row)
{
    constexpr int lanes[] = {1, 0, 2, 1, 2, 0, 1, 2, 0, 1, 2, 1, 0, 2, 1, 0};
    return lanes[row%16];
}

Rectangle GetTankNodeRect(int specIndex, int screenWidth, int screenHeight, float scroll)
{
    float treeWidth = GetTechTreeWidth(screenWidth);
    float marginX = 20.0f;
    float mainWidth = treeWidth - GetPremiumStripWidth(screenWidth) - 14.0f;
    float laneSpan = std::max(92.0f, (mainWidth - marginX*2.0f)/6.0f);
    float nodeWidth = laneSpan*0.90f;
    int clamped = std::clamp(specIndex, 0, kTankSpecCount - 1);
    float lane = kTankTreeLane[clamped];
    int rank = std::max(0, static_cast<int>(kTankTreeRank[clamped]));
    float nodeHeight = 74.0f;
    float step = 86.0f;
    return {marginX + lane*laneSpan, GetTechTreeTop(screenHeight) + rank*step - scroll, nodeWidth, nodeHeight};
}

Rectangle GetTankRowRect(int row, int screenWidth, int screenHeight, float scroll)
{
    return GetTankNodeRect(row, screenWidth, screenHeight, scroll);
}

float GetTankTreeMaxScroll(int screenWidth, int screenHeight)
{
    (void)screenWidth;
    float contentBottom = GetTechTreeTop(screenHeight) + 7.0f*86.0f + 74.0f;
    return std::max(0.0f, contentBottom - GetTechTreeViewportBottom(screenHeight) + 12.0f);
}

Rectangle GetClassTabRect(int tab, int screenWidth)
{
    return {screenWidth*0.5f - 218.0f + tab*224.0f, 108.0f, 212.0f, 40.0f};
}

void DrawTankSelectMenu(int screenWidth, int screenHeight, Nation nation, int selectedRow, int thunderMetal,
                        unsigned long long tankMask, float scroll, bool previewMode)
{
    int treeSpecs[kNationTankTreeSize];
    GetNationTankTreeIndices(nation, treeSpecs);
    bool premiumSelected = selectedRow >= kNationTankTreeSize;
    int selectedSpecIndex = premiumSelected
        ? kPremiumTankBase + (selectedRow - kNationTankTreeSize)%kPremiumTankCount
        : treeSpecs[selectedRow%kNationTankTreeSize];

    if (previewMode)
    {
        const TankSpec& selected = GetTankSpec(selectedSpecIndex);
        DrawPreviewModeOverlay(screenWidth, screenHeight, selected.name, GetTankBattleRating(selectedSpecIndex));
        return;
    }

    Vector2 mouse = GetMousePosition();
    Color nationColor = GetNationInterfaceColor(nation);
    bool selUnlocked = IsTankUnlocked(selectedSpecIndex, tankMask);
    DrawTopBar(screenWidth, screenHeight, static_cast<int>(nation), true, thunderMetal, selUnlocked);

    float treeTop = GetTechTreeTop(screenHeight);
    float viewportBottom = GetTechTreeViewportBottom(screenHeight);
    float viewportHeight = viewportBottom - treeTop;
    BeginScissorMode(0, static_cast<int>(treeTop), static_cast<int>(GetTechTreeWidth(screenWidth)), static_cast<int>(viewportHeight));

    for (int n = 0; n < kNationTankTreeSize; ++n)
    {
        int specIndex = treeSpecs[n];
        Rectangle rb = GetTankNodeRect(specIndex, screenWidth, screenHeight, scroll);
        int parents[2] = {kTankTreeParent1[specIndex], kTankTreeParent2[specIndex]};
        for (int p = 0; p < 2; ++p)
        {
            int parent = parents[p];
            if (parent < 0) continue;
            Rectangle ra = GetTankNodeRect(parent, screenWidth, screenHeight, scroll);
            Vector2 from = {ra.x + ra.width*0.5f, ra.y + ra.height};
            Vector2 to = {rb.x + rb.width*0.5f, rb.y};
            bool bothUnlocked = IsTankUnlocked(parent, tankMask) && IsTankUnlocked(specIndex, tankMask);
            DrawLineEx(from, to, 2.5f, bothUnlocked ? Color{120, 170, 235, 190} : Color{96, 118, 146, 110});
        }
    }

    bool tooltipShown = false;
    const TankSpec* tipSpec = nullptr;
    int tipIndex = 0;
    bool tipUnlocked = false, tipResearchable = false, tipPremium = false;

    for (int n = 0; n < kNationTankTreeSize; ++n)
    {
        int specIndex = treeSpecs[n];
        const TankSpec& spec = GetTankSpec(specIndex);
        Rectangle card = GetTankNodeRect(specIndex, screenWidth, screenHeight, scroll);
        if (card.y + card.height < treeTop || card.y > viewportBottom) continue;
        bool selected = specIndex == selectedSpecIndex;
        bool unlocked = IsTankUnlocked(specIndex, tankMask);
        bool researchable = CanResearchTank(specIndex, tankMask);
        bool hovered = CheckCollisionPointRec(mouse, card);
        float br = GetTankBattleRating(specIndex);

        DrawCardFrame(card, unlocked, selected, hovered, researchable, false, Color{104, 176, 250, 235});
        int cardX = static_cast<int>(card.x);
        Color silColor = unlocked ? Color{206, 224, 242, 225} : Color{156, 174, 194, 170};
        DrawTankSilhouette({card.x + 6.0f, card.y + 20.0f, card.width - 12.0f, 25.0f}, spec, silColor);
        int nameFont = MeasureText(spec.name, 10) > static_cast<int>(card.width) - 38 ? 9 : 10;
        DrawText(FitText(spec.name, nameFont, card.width - 38.0f).c_str(), cardX + 7,
                 static_cast<int>(card.y) + 4, nameFont, unlocked ? RAYWHITE : Color{190, 202, 216, 255});
        DrawBattleRatingBadge(card.x + card.width - 32.0f, card.y + 4.0f, br, 9, 29.0f, 15.0f);

        float costY = card.y + card.height - 18.0f;
        if (unlocked)
        {
            DrawText("OWNED", cardX + 7, static_cast<int>(costY), 10, Color{116, 226, 140, 255});
        }
        else if (!researchable)
        {
            DrawText("LOCKED", cardX + 7, static_cast<int>(costY), 10, Color{142, 152, 164, 220});
        }
        else
        {
            int cost = GetTankUnlockCost(spec);
            Color costCol = thunderMetal >= cost ? Color{232, 212, 154, 255} : Color{176, 142, 110, 230};
            DrawCostRow(card.x + 7.0f, costY, TextFormat("%d", cost), 1, costCol);
        }
        if (hovered)
        {
            tooltipShown = true;
            tipSpec = &spec;
            tipIndex = specIndex;
            tipUnlocked = unlocked;
            tipResearchable = researchable;
            tipPremium = false;
        }
    }

    // Premium tank strip
    {
        float stripW = GetPremiumStripWidth(screenWidth);
        float stripX = GetTechTreeWidth(screenWidth) - stripW - 4.0f;
        const char* header = "PREMIUM";
        DrawText(header, static_cast<int>(stripX + stripW*0.5f - MeasureText(header, 12)*0.5f),
                 static_cast<int>(treeTop) + 4, 12, Color{235, 100, 112, 240});
        DrawLine(static_cast<int>(stripX) + 4, static_cast<int>(treeTop) + 22, static_cast<int>(stripX + stripW) - 4,
                 static_cast<int>(treeTop) + 22, Color{160, 60, 70, 150});
        for (int pi = 0; pi < kPremiumTankCount; ++pi)
        {
            int specIndex = kPremiumTankBase + pi;
            const TankSpec& spec = GetTankSpec(specIndex);
            Rectangle rect = GetTankPremiumRect(pi, screenWidth, screenHeight, scroll);
            if (rect.y + rect.height < treeTop || rect.y > viewportBottom) continue;
            bool unlocked = IsTankUnlocked(specIndex, tankMask);
            bool selected = specIndex == selectedSpecIndex;
            bool hovered = CheckCollisionPointRec(mouse, rect);
            float br = GetTankBattleRating(specIndex);
            DrawCardFrame(rect, unlocked, selected, hovered, true, true, Color{226, 92, 104, 235});
            int x = static_cast<int>(rect.x);
            Color nameCol = unlocked ? RAYWHITE : Color{230, 186, 192, 255};
            int nameFont = MeasureText(spec.name, 10) > static_cast<int>(rect.width) - 38 ? 9 : 10;
            DrawText(FitText(spec.name, nameFont, rect.width - 38.0f).c_str(), x + 6,
                     static_cast<int>(rect.y) + 5, nameFont, nameCol);
            DrawBattleRatingBadge(rect.x + rect.width - 32.0f, rect.y + 4.0f, br, 9, 29.0f, 15.0f);
            DrawTankSilhouette({rect.x + 8.0f, rect.y + 20.0f, rect.width - 16.0f, 24.0f}, spec,
                               Color{236, 168, 176, static_cast<unsigned char>(unlocked ? 225 : 160)});
            if (unlocked)
                DrawText("OWNED", x + 7, static_cast<int>(rect.y + rect.height) - 18, 10, Color{116, 226, 140, 255});
            else
                DrawCostRow(rect.x + 7.0f, rect.y + rect.height - 18.0f, TextFormat("%d", kPremiumTankCost[pi]), 2,
                            Color{255, 150, 162, 255});
            if (hovered)
            {
                tooltipShown = true;
                tipSpec = &spec;
                tipIndex = specIndex;
                tipUnlocked = unlocked;
                tipResearchable = true;
                tipPremium = true;
            }
        }
    }
    EndScissorMode();

    float maxScroll = GetTankTreeMaxScroll(screenWidth, screenHeight);
    if (maxScroll > 1.0f)
    {
        float trackX = GetTechTreeWidth(screenWidth) - 9.0f;
        DrawRectangle(static_cast<int>(trackX), static_cast<int>(treeTop), 5, static_cast<int>(viewportHeight), Color{255, 255, 255, 26});
        float thumbHeight = std::max(32.0f, viewportHeight*viewportHeight/(viewportHeight + maxScroll));
        float thumbY = treeTop + (viewportHeight - thumbHeight)*(scroll/maxScroll);
        DrawRectangle(static_cast<int>(trackX), static_cast<int>(thumbY), 5, static_cast<int>(thumbHeight), Color{198, 170, 82, 210});
    }

    // ---- Right sidebar: selected tank card ----
    const TankSpec& sel = GetTankSpec(selectedSpecIndex);
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);
    DrawGlassPanel(sidebar, 0.045f, Color{nationColor.r, nationColor.g, nationColor.b, 185});
    DrawRectangle(static_cast<int>(sidebar.x) + 1, static_cast<int>(sidebar.y) + 1, 4, static_cast<int>(sidebar.height) - 2,
                  selUnlocked ? nationColor : Color{88, 93, 96, 255});
    int sideX = static_cast<int>(sidebar.x) + 18;
    int sideY = static_cast<int>(sidebar.y) + 12;
    int sideWidth = static_cast<int>(sidebar.width) - 36;
    float selBr = GetTankBattleRating(selectedSpecIndex);
    DrawText(FitText(sel.name, 22, sidebar.width - 92.0f).c_str(), sideX, sideY, 22,
             selUnlocked ? RAYWHITE : Color{158, 166, 176, 255});
    DrawBattleRatingBadge(sidebar.x + sidebar.width - 62.0f, sidebar.y + 14.0f, selBr, 11, 46.0f, 20.0f);
    DrawText(FitText(TextFormat("%s  |  %d  |  TIER %d", GetNationName(sel.nation), sel.year, sel.tier), 12, sidebar.width - 36.0f).c_str(),
             sideX, sideY + 26, 12, nationColor);
    DrawText("HISTORICAL ARMOUR", sideX, sideY + 42, 11, Color{164, 176, 190, 220});

    DrawText("PERFORMANCE", sideX, sideY + 64, 11, kAmber);
    DrawMenuStatBar("FIREPOWER", sel.gun.penetration, sideX, sideY + 82, sideWidth, 30.0f, 450.0f);
    DrawMenuStatBar("PROTECTION", sel.armor.hullFront, sideX, sideY + 102, sideWidth, 10.0f, 350.0f);
    DrawMenuStatBar("MOBILITY", sel.maxSpeed, sideX, sideY + 122, sideWidth, 5.0f, 22.0f);
    DrawMenuStatBar("CREW", static_cast<float>(sel.rrw), sideX, sideY + 142, sideWidth, 1.0f, 5.0f);

    DrawText("DETAILS", sideX, sideY + 162, 11, kAmber);
    DrawText(TextFormat("Gun: %.0f mm AP  |  %.1f s reload  |  %.0f m/s", sel.gun.penetration, sel.gun.reloadTime, sel.gun.muzzleVelocity),
             sideX, sideY + 180, 12, Color{210, 220, 228, 235});
    DrawText(TextFormat("Hull armour: %.0f / %.0f / %.0f mm (front/side/rear)", sel.armor.hullFront, sel.armor.hullSide, sel.armor.hullRear),
             sideX, sideY + 198, 12, Color{204, 214, 222, 230});
    DrawText(TextFormat("Turret: %.0f / %.0f mm  |  Speed: %.0f km/h  |  HP %.0f", sel.armor.turretFront, sel.armor.turretSide,
                        sel.maxSpeed*3.6f, sel.hitpoints),
             sideX, sideY + 216, 12, Color{204, 214, 222, 230});
    DrawText(TextFormat("Weak glacis x%.2f  |  Weak mantlet x%.2f", sel.weakGlacis, sel.weakMantlet),
             sideX, sideY + 234, 12, Color{178, 190, 204, 220});

    DrawText("OPPOSITION", sideX, sideY + 258, 11, kAmber);
    Rectangle opp = {sidebar.x + 14.0f, sidebar.y + 286.0f, sidebar.width - 28.0f, 108.0f};
    DrawRectangleRounded(opp, 0.08f, 8, Color{10, 14, 20, 190});
    DrawRectangleRoundedLinesEx(opp, 0.08f, 8, 1.0f, Color{86, 98, 114, 170});
    int ox = static_cast<int>(opp.x) + 12;
    int oy = static_cast<int>(opp.y) + 10;
    DrawText(g_ffaMode ? "FREE-FOR-ALL" : "OPPOSITION", ox, oy, 14,
             g_ffaMode ? Color{255, 96, 78, 255} : kAmber);
    const char* enemyNationName = g_enemyNationPick < 0 ? "HISTORICAL (AUTO)" : GetNationName(static_cast<Nation>(g_enemyNationPick));
    const char* strengthName = g_enemyTierOffset == 0 ? "EQUAL TIER" : (g_enemyTierOffset == -1 ? "WEAKER (-1)" : "MUCH WEAKER (-2)");
    DrawText(TextFormat("nation:   %s", enemyNationName), ox, oy + 24, 12, RAYWHITE);
    DrawText(TextFormat("strength: %s", strengthName), ox, oy + 42, 12, RAYWHITE);
    DrawText("N nation  |  M strength  |  F free-for-all", ox, oy + 70, 10, Color{164, 176, 190, 220});
    DrawText("W/S drive  A/D steer  LMB cannon  SPACE mg", ox, oy + 86, 10, Color{142, 154, 168, 210});

    Rectangle researchButton = GetResearchButtonRect(screenWidth, screenHeight);
    bool researchHovered = CheckCollisionPointRec(mouse, researchButton);
    if (!selUnlocked)
    {
        bool affordable = false;
        bool parentReady = true;
        const char* actionText = "RESEARCH";
        const char* statusText = "";
        Color statusColor = GOLD;
        Color fill = Color{96, 74, 28, 235};
        Color border = kAmber;
        Color textColor = RAYWHITE;
        if (premiumSelected)
        {
            int rdCost = kPremiumTankCost[(selectedRow - kNationTankTreeSize)%kPremiumTankCount];
            affordable = g_redDiamonds >= rdCost;
            statusText = TextFormat("CUSTOM PRICE: %d RED DIAMONDS", rdCost);
            statusColor = affordable ? Color{250, 130, 140, 255} : Color{224, 118, 92, 255};
            actionText = affordable ? "BUY CUSTOM" : "NOT ENOUGH RD";
            fill = affordable ? Color{118, 40, 48, 235} : Color{54, 58, 62, 225};
            border = affordable ? Color{236, 96, 110, 255} : Color{98, 102, 108, 200};
            textColor = affordable ? RAYWHITE : Color{150, 154, 158, 255};
        }
        else
        {
            parentReady = CanResearchTank(selectedSpecIndex, tankMask);
            int cost = GetTankUnlockCost(sel);
            affordable = thunderMetal >= cost;
            if (!parentReady)
            {
                int pa = kTankTreeParent1[selectedSpecIndex];
                int pb = kTankTreeParent2[selectedSpecIndex];
                int needed = pa >= 0 ? pa : pb;
                const char* parentName = needed >= 0 ? GetTankSpec(needed).name : "the parent";
                statusText = TextFormat("REQUIRES: %s", parentName);
                statusColor = Color{224, 112, 86, 255};
                actionText = "PARENT FIRST";
                fill = Color{48, 50, 54, 225};
                border = Color{92, 96, 100, 200};
                textColor = Color{144, 148, 152, 255};
            }
            else
            {
                statusText = TextFormat("RESEARCH COST: %d TM", cost);
                statusColor = affordable ? GOLD : Color{224, 112, 86, 255};
                actionText = affordable ? "RESEARCH" : "NOT ENOUGH TM";
                fill = affordable ? (researchHovered ? Color{152, 122, 46, 255} : Color{112, 88, 32, 255}) : Color{54, 58, 62, 225};
                border = affordable ? kAmber : Color{98, 102, 108, 200};
                textColor = affordable ? RAYWHITE : Color{150, 154, 158, 255};
            }
        }
        DrawText(FitText(statusText, 12, sidebar.width - 36.0f).c_str(), sideX, static_cast<int>(researchButton.y) - 22, 12, statusColor);
        DrawRectangleRounded(researchButton, 0.16f, 8, fill);
        DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.2f, border);
        DrawText(actionText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(actionText, 15)*0.5f),
                 static_cast<int>(researchButton.y) + 10, 15, textColor);
    }
    else
    {
        DrawText("MACHINE READY - OWNED", sideX, static_cast<int>(researchButton.y) - 22, 12, Color{116, 226, 140, 255});
        DrawRectangleRounded(researchButton, 0.16f, 8, Color{34, 48, 38, 235});
        DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.0f, Color{92, 132, 100, 200});
        const char* ownedText = "OWNED - READY TO DEPLOY";
        DrawText(ownedText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(ownedText, 13)*0.5f),
                 static_cast<int>(researchButton.y) + 11, 13, Color{150, 196, 160, 255});
    }

    Rectangle mpButton = GetTankMultiplayerButtonRect(screenWidth, screenHeight);
    bool mpHover = CheckCollisionPointRec(mouse, mpButton) && selUnlocked;
    DrawRectangleRounded(mpButton, 0.16f, 8, selUnlocked ? (mpHover ? Color{58, 42, 22, 250} : Color{34, 26, 16, 235}) : Color{34, 36, 40, 220});
    DrawRectangleRoundedLinesEx(mpButton, 0.16f, 8, 1.2f, selUnlocked ? (mpHover ? Color{255, 170, 60, 255} : Color{150, 100, 44, 220}) : Color{84, 88, 94, 200});
    const char* mpText = "INTO MULTIPLAYER BATTLE";
    DrawText(mpText, static_cast<int>(mpButton.x + mpButton.width*0.5f - MeasureText(mpText, 15)*0.5f),
             static_cast<int>(mpButton.y) + 12, 15, selUnlocked ? Color{235, 210, 165, 255} : Color{134, 138, 144, 230});

    DrawCrewLineupBar(screenWidth, screenHeight, sel.name, selBr, nationColor, selUnlocked, true);

    if (tooltipShown && tipSpec)
    {
        float br = GetTankBattleRating(tipIndex);
        const char* action = "LOCKED";
        if (tipUnlocked) action = "OWNED - ENTER TO DEPLOY";
        else if (tipPremium)
        {
            int rdCost = kPremiumTankCost[tipIndex - kPremiumTankBase];
            action = g_redDiamonds >= rdCost ? TextFormat("BUY - R  |  %d RD", rdCost) : TextFormat("NEED %d RD", rdCost);
        }
        else if (!tipResearchable) action = "LOCKED - RESEARCH PARENT FIRST";
        else
        {
            int cost = GetTankUnlockCost(*tipSpec);
            action = thunderMetal >= cost ? TextFormat("RESEARCH - R  |  %d TM", cost) : TextFormat("NEED %d TM", cost);
        }
        const char* subLine = TextFormat("%s  |  %d  |  TIER %d", GetNationName(tipSpec->nation), tipSpec->year, tipSpec->tier);
        const char* line1 = TextFormat("Gun %.0f mm AP  |  %.1f s reload  |  %.0f m/s",
                                       tipSpec->gun.penetration, tipSpec->gun.reloadTime, tipSpec->gun.muzzleVelocity);
        const char* line2 = TextFormat("Armour %.0f/%.0f/%.0f mm  |  Speed %.0f km/h  |  HP %.0f",
                                       tipSpec->armor.hullFront, tipSpec->armor.hullSide, tipSpec->armor.hullRear,
                                       tipSpec->maxSpeed*3.6f, tipSpec->hitpoints);
        DrawTooltipBox(screenWidth, screenHeight, mouse, tipSpec->name, br,
                       tipPremium ? Color{230, 92, 104, 255} : nationColor, subLine, line1, line2, action);
    }
}

// Drifting battlefield embers — the dark warm identity shared with the
// launcher. Static field, respawning sparks, cheap enough for every menu.
static void DrawMenuEmbers(int screenWidth, int screenHeight)
{
    struct Spark { float x, y, speed, wobble, size; unsigned char heat; };
    static std::vector<Spark> sparks;
    static int sw = 0, sh = 0;
    if (sparks.empty() || sw != screenWidth || sh != screenHeight)
    {
        sparks.clear();
        sw = screenWidth; sh = screenHeight;
        for (int i = 0; i < 100; ++i)
        {
            sparks.push_back({static_cast<float>(GetRandomValue(0, screenWidth)),
                              static_cast<float>(GetRandomValue(0, screenHeight)),
                              static_cast<float>(GetRandomValue(10, 48)),
                              static_cast<float>(GetRandomValue(0, 628))/100.0f,
                              static_cast<float>(GetRandomValue(10, 26))/10.0f,
                              static_cast<unsigned char>(GetRandomValue(110, 255))});
        }
    }
    float dt = std::min(GetFrameTime(), 0.05f);
    float t = static_cast<float>(GetTime());
    for (Spark& s : sparks)
    {
        s.y -= s.speed*dt;
        s.x += sinf(t*1.6f + s.wobble*6.0f)*11.0f*dt;
        if (s.y < -8.0f) { s.y = static_cast<float>(screenHeight) + 6.0f; s.x = static_cast<float>(GetRandomValue(0, screenWidth)); }
        DrawCircle(static_cast<int>(s.x), static_cast<int>(s.y), s.size*2.4f, {150, 55, 10, 14});
        DrawCircle(static_cast<int>(s.x), static_cast<int>(s.y), s.size, {240, static_cast<unsigned char>(s.heat/2 + 55), 24, 170});
    }
}

void DrawNationSelectMenu(int screenWidth, int screenHeight, int selectedNation, int thunderMetal, Texture2D logoTexture, const std::string& callsign, bool armourMode)
{
    Vector2 mouse = GetMousePosition();
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{8, 8, 10, 255}, Color{30, 18, 10, 255});
    DrawRectangleGradientV(0, static_cast<int>(screenHeight*0.70f), screenWidth, static_cast<int>(screenHeight*0.30f), Color{0, 0, 0, 0}, Color{85, 36, 8, 55});
    DrawMenuEmbers(screenWidth, screenHeight);
    DrawRectangle(0, 0, screenWidth, 96, Color{4, 4, 6, 200});

    const char* title = "WAR CHAOS";
    DrawText(title, screenWidth/2 - MeasureText(title, 38)/2 + 2, 16, 38, Color{0, 0, 0, 150});
    DrawText(title, screenWidth/2 - MeasureText(title, 38)/2, 14, 38, Color{218, 200, 162, 255});

    // Cooler thunder metal counter with glow
    DrawRectangleRounded({static_cast<float>(screenWidth) - 300.0f, 20.0f, 270.0f, 40.0f}, 0.5f, 8, {4, 4, 6, 220});
    DrawRectangleRoundedLines({static_cast<float>(screenWidth) - 300.0f, 20.0f, 270.0f, 40.0f}, 0.5f, 2.0f, GOLD);
    DrawText(TextFormat("THUNDER METAL  %05d", thunderMetal), screenWidth - 280, 30, 22, GOLD);
    DrawText(kGameVersion, screenWidth - 280, 54, 16, Color{150, 160, 162, 180});
    {
        std::string remoteVersion;
        if (UpdateCheckStatus(remoteVersion) == 2)
        {
            float pulse = 0.72f + 0.28f*sinf(static_cast<float>(GetTime())*3.4f);
            Color banner = {255, 190, 80, static_cast<unsigned char>(255*pulse)};
            const char* text = TextFormat("UPDATE v%s AVAILABLE — run the launcher", remoteVersion.c_str());
            DrawText(text, screenWidth - 280 - MeasureText(text, 16) + MeasureText(kGameVersion, 16), 78, 16, banner);
        }
    }

    // Logged-in callsign in the top-left corner, with the golden #OWNER badge
    // when the account is the owner (is_dev, role=owner, or the owner user id).
    if (!callsign.empty())
    {
        const char* pilotText = TextFormat("PILOT: %s", callsign.c_str());
        DrawText(pilotText, 24, 32, 18, GOLD);
        if (IsOwnerAccount())
        {
            DrawOwnerBadge(24 + MeasureText(pilotText, 18) + 10, 33, 14);
            DrawText("ALL VEHICLES UNLOCKED", 24, 56, 14, Color{255, 215, 0, 200});
        }
    }

    // Logo centred above the nation cards. Painted artwork scales to a fixed
    // badge height preserving aspect; the fallback pixel art keeps its crisp
    // 2x integer scaling.
    float logoAspect = static_cast<float>(logoTexture.width)/static_cast<float>(logoTexture.height);
    float logoHeight = logoTexture.width > 64 ? 108.0f : kLogoHeight*2.0f;
    float logoWidth = logoHeight*logoAspect;
    Rectangle logoDest = {screenWidth*0.5f - logoWidth*0.5f, logoTexture.width > 64 ? 44.0f : 56.0f,
                          logoWidth, logoHeight};
    DrawTexturePro(logoTexture, {0.0f, 0.0f, static_cast<float>(logoTexture.width), static_cast<float>(logoTexture.height)},
                   logoDest, {0.0f, 0.0f}, 0.0f, WHITE);

    const char* subtitle = armourMode ? "CHOOSE YOUR ARMOUR DIVISION" : "CHOOSE YOUR AIR FORCE";
    DrawText(subtitle, screenWidth/2 - MeasureText(subtitle, 19)/2, 162, 19, Color{205, 218, 220, 225});

    // Card sizing: smaller for tanks
    float cardScale = armourMode ? 0.85f : 1.0f;

    for (int nation = 0; nation < 4; ++nation)
    {
        Rectangle baseCard = GetNationCardRect(nation, screenWidth, screenHeight);
        Rectangle card = baseCard;
        if (armourMode)
        {
            card.width *= cardScale;
            card.height *= cardScale;
            card.x = baseCard.x + (baseCard.width - card.width) * 0.5f;
            card.y = baseCard.y + (baseCard.height - card.height) * 0.1f;
        }
        bool hovered = CheckCollisionPointRec(mouse, card);
        bool selected = nation == selectedNation;
        Color nationColor = GetNationInterfaceColor(static_cast<Nation>(nation));

        Color fill = hovered || selected ? Color{34, 50, 58, 245} : Color{20, 30, 38, 235};
        DrawRectangleRounded(card, 0.06f, 8, fill);
        DrawRectangleRoundedLines(card, 0.06f, 8, selected ? GOLD : (hovered ? nationColor : Color{88, 98, 102, 255}));
        if (selected) DrawRectangleRoundedLines({card.x - 2.0f, card.y - 2.0f, card.width + 4.0f, card.height + 4.0f}, 0.06f, 8, GOLD);

        // Nation colour banner.
        DrawRectangleRounded({card.x + 1.0f, card.y + 1.0f, card.width - 2.0f, 10.0f}, 0.4f, 6, nationColor);

        int x = static_cast<int>(card.x) + 20;
        int y = static_cast<int>(card.y) + 30;

        if (armourMode)
        {
            // Tank descriptions
            const char* tankNames[] = {
                "MATILDA II - INFANTRY TANK",
                "M4 SHERMAN - MEDIUM TANK",
                "T-34/85 - MEDIUM TANK",
                "TIGER I - HEAVY TANK"
            };
            const char* tankDescs[] = {
                "British infantry tank with thick armour",
                "American reliable workhorse medium tank",
                "Soviet sloped armour breakthrough tank",
                "German heavy tank with devastating firepower"
            };
            DrawText(tankNames[nation], x, y, 22, RAYWHITE);
            DrawText(tankDescs[nation], x, y + 28, 14, nationColor);
            DrawText("TANK DIVISION", x, y + 52, 15, Color{215, 129, 59, 235});
        }
        else
        {
            const char* nationName = nation == static_cast<int>(Nation::Axis) ? "AXIS / ALT-HISTORY" : GetNationName(static_cast<Nation>(nation));
            DrawText(nationName, x, y, 22, RAYWHITE);
            DrawText(GetNationSubtitle(nation), x, y + 28, 14, nationColor);

            // Era span from the actual roster.
            int firstYear = GetAircraftSpec(nation*kAircraftsPerNation).year;
            int lastYear = GetAircraftSpec(nation*kAircraftsPerNation + kAircraftsPerNation - 1).year;
            DrawText(TextFormat("%d - %d", firstYear, lastYear), x, y + 52, 15, Color{215, 220, 222, 230});
            DrawText(TextFormat("%d aircraft", kAircraftsPerNation), x, y + 76, 14, Color{180, 190, 192, 220});
        }

        const char* enterText = hovered || selected ? "CLICK OR PRESS ENTER" : "";
        DrawText(enterText, x, static_cast<int>(card.y + card.height) - 30, 13, GOLD);
    }

    // Sparkling particles at bottom for tank tab
    if (armourMode)
    {
        static struct TSpark { float x, y, speed; } tankSparks[30];
        static bool tankSparksInit = false;
        if (!tankSparksInit)
        {
            for (int i = 0; i < 30; ++i)
            {
                tankSparks[i].x = static_cast<float>(GetRandomValue(0, screenWidth));
                tankSparks[i].y = static_cast<float>(GetRandomValue(screenHeight*0.85f, screenHeight));
                tankSparks[i].speed = static_cast<float>(GetRandomValue(2, 8));
            }
            tankSparksInit = true;
        }
        float t = static_cast<float>(GetTime());
        for (auto& s : tankSparks)
        {
            s.y -= s.speed * 0.5f * GetFrameTime();
            s.x += sinf(t*2.0f + s.speed*3.0f)*8.0f*GetFrameTime();
            if (s.y < screenHeight*0.80f) { s.y = static_cast<float>(screenHeight); s.x = static_cast<float>(GetRandomValue(0, screenWidth)); }
            Color sparkCol = {255, 220, 100, static_cast<unsigned char>(150 + 100 * sinf(t*3.0f + s.speed))};
            DrawCircle(static_cast<int>(s.x), static_cast<int>(s.y), 2.0f, sparkCol);
            DrawCircle(static_cast<int>(s.x), static_cast<int>(s.y), 1.0f, {255, 255, 255, 220});
        }
    }

    DrawText("Left/Right: choose division   |   Enter/click: open tree   |   Esc: quit",
             24, screenHeight - 30, 13, Color{150, 160, 162, 200});
    const char* supportText = "Support & Bug Reports: warchaossupport@duckduckgo.com";
    DrawText(supportText, screenWidth - MeasureText(supportText, 13) - 24, screenHeight - 30, 13, Color{150, 160, 162, 170});
}



int GetTechNodeLane(int row)
{
    constexpr int lanes[] = {1, 0, 2, 1, 0, 2, 0, 1, 2, 1};
    return lanes[row%10];
}

Rectangle GetTechNodeRect(int specIndex, int screenWidth, int screenHeight, float scroll)
{
    float treeWidth = GetTechTreeWidth(screenWidth);
    float marginX = std::max(14.0f, treeWidth*0.018f);
    float mainWidth = treeWidth - GetPremiumStripWidth(screenWidth) - 14.0f;
    float laneSpan = std::max(92.0f, (mainWidth - marginX*2.0f)/6.0f);
    float nodeWidth = laneSpan*0.90f;
    float lane = kAircraftTreeLane[std::clamp(specIndex, 0, kAircraftSpecCount - 1)];
    int rank = kAircraftTreeRank[std::clamp(specIndex, 0, kAircraftSpecCount - 1)];
    float top = GetTechTreeTop(screenHeight);
    float step = GetTechNodeStep(screenHeight);
    float nodeHeight = GetTechNodeHeight(screenHeight);

    return {
        marginX + lane*laneSpan,
        top + rank*step - scroll,
        nodeWidth,
        nodeHeight
    };
}

Rectangle GetLanTreeButtonRect(int screenWidth, int screenHeight)
{
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);
    return {sidebar.x + 18.0f, static_cast<float>(screenHeight) - 132.0f, sidebar.width - 36.0f, 42.0f};
}

// Workshop rects are captured as the sidebar draws itself every frame: the
// content flows top-down with variable height, so the only positions that are
// guaranteed to match the pixels are the ones the draw pass itself used.
static Rectangle s_fighterRects[5] = {};
static Rectangle s_ordnanceRects[2] = {};

void DrawTechTreeMenu(int screenWidth, int screenHeight, int selectedSpecIndex, int thunderMetal, unsigned long long unlockedMask, float treeScroll, int menuNation, bool previewMode)
{
    int safeSelected = std::clamp(selectedSpecIndex, 0, kAircraftSpecCount - 1);
    const AircraftSpec& selected = GetAircraftSpec(safeSelected);
    float selectedBr = GetAircraftBattleRating(safeSelected);

    if (previewMode)
    {
        DrawPreviewModeOverlay(screenWidth, screenHeight, selected.name, selectedBr);
        return;
    }

    Vector2 mouse = GetMousePosition();
    bool axisTree = menuNation == static_cast<int>(Nation::Axis);
    bool selectedUnlocked = IsAircraftUnlocked(safeSelected, unlockedMask);

    (void)axisTree;
    DrawTopBar(screenWidth, screenHeight, menuNation, false, thunderMetal, selectedUnlocked);

    float treeTop = GetTechTreeTop(screenHeight);
    float viewportBottom = GetTechTreeViewportBottom(screenHeight);
    float viewportHeight = viewportBottom - treeTop;

    BeginScissorMode(0, static_cast<int>(treeTop), static_cast<int>(GetTechTreeWidth(screenWidth)), static_cast<int>(viewportHeight));

    int treeIdx[kNationTreeSize];
    GetNationTreeIndices(menuNation, treeIdx);

    // ---- Parentage edges first, so cards paint over the web. ----
    for (int n = 0; n < kNationTreeSize; ++n)
    {
        int index = treeIdx[n];
        Rectangle b = GetTechNodeRect(index, screenWidth, screenHeight, treeScroll);
        int parents[2] = {kAircraftTreeParent1[index], kAircraftTreeParent2[index]};
        for (int p = 0; p < 2; ++p)
        {
            int parent = parents[p];
            if (parent < 0) continue;
            Rectangle a = GetTechNodeRect(parent, screenWidth, screenHeight, treeScroll);
            Vector2 from = {a.x + a.width*0.5f, a.y + a.height};
            Vector2 to = {b.x + b.width*0.5f, b.y};
            bool bothUnlocked = IsAircraftUnlocked(parent, unlockedMask) && IsAircraftUnlocked(index, unlockedMask);
            DrawLineEx(from, to, 2.5f, bothUnlocked ? Color{120, 170, 235, 190} : Color{96, 118, 146, 110});
        }
    }

    bool tooltipShown = false;
    const AircraftSpec* tipSpec = nullptr;
    int tipIndex = -1;
    bool tipUnlocked = false;
    bool tipResearchable = false;
    bool tipCustom = false;
    int tipVariantOwner = -1;

    // ---- The tree proper: blue machines, researchable with Thunder Metal. ----
    for (int n = 0; n < kNationTreeSize; ++n)
    {
        int index = treeIdx[n];
        const AircraftSpec& spec = GetAircraftSpec(index);
        Rectangle rect = GetTechNodeRect(index, screenWidth, screenHeight, treeScroll);
        if (rect.y + rect.height < treeTop || rect.y > viewportBottom) continue;

        bool unlocked = IsAircraftUnlocked(index, unlockedMask);
        bool isSelected = index == safeSelected;
        bool hovered = CheckCollisionPointRec(mouse, rect);
        bool researchable = CanResearchAircraft(index, unlockedMask);
        int variantOwner = AircraftVariantOwner(index);
        float br = GetAircraftBattleRating(index);

        DrawCardFrame(rect, unlocked, isSelected, hovered, researchable, false, Color{104, 176, 250, 235});
        DrawAircraftSilhouette({rect.x + 6.0f, rect.y + 19.0f, rect.width - 12.0f, 27.0f}, spec,
                               unlocked ? Color{208, 226, 244, 228} : Color{154, 174, 196, 172});
        int x = static_cast<int>(rect.x) + 7;
        int nameFont = MeasureText(spec.name, 10) > static_cast<int>(rect.width) - 38 ? 9 : 10;
        DrawText(FitText(spec.name, nameFont, rect.width - 38.0f).c_str(), x, static_cast<int>(rect.y) + 4, nameFont,
                 unlocked ? RAYWHITE : Color{190, 202, 216, 255});
        DrawBattleRatingBadge(rect.x + rect.width - 32.0f, rect.y + 4.0f, br, 9, 29.0f, 15.0f);

        float costY = rect.y + rect.height - 18.0f;
        if (unlocked)
        {
            DrawText("OWNED", x, static_cast<int>(costY), 10, Color{116, 226, 140, 255});
        }
        else if (variantOwner >= 0)
        {
            DrawText("FAMILY", x, static_cast<int>(costY), 10, Color{152, 174, 204, 235});
        }
        else if (!researchable)
        {
            DrawText("LOCKED", x, static_cast<int>(costY), 10, Color{142, 152, 164, 220});
        }
        else
        {
            int cost = GetAircraftUnlockCost(spec);
            Color costCol = thunderMetal >= cost ? Color{232, 212, 154, 255} : Color{176, 142, 110, 230};
            DrawCostRow(rect.x + 7.0f, costY, TextFormat("%d", cost), 1, costCol);
        }
        if (hovered)
        {
            tooltipShown = true;
            tipSpec = &spec;
            tipIndex = index;
            tipUnlocked = unlocked;
            tipResearchable = researchable;
            tipCustom = false;
            tipVariantOwner = variantOwner;
        }
    }

    // ---- Premium strip: red diamond machines down the right edge of the tree. ----
    {
        float stripW = GetPremiumStripWidth(screenWidth);
        float stripX = GetTechTreeWidth(screenWidth) - stripW - 4.0f;
        const char* header = "PREMIUM";
        DrawText(header, static_cast<int>(stripX + stripW*0.5f - MeasureText(header, 12)*0.5f),
                 static_cast<int>(treeTop) + 4, 12, Color{235, 100, 112, 240});
        DrawLine(static_cast<int>(stripX) + 4, static_cast<int>(treeTop) + 22,
                 static_cast<int>(stripX + stripW) - 4, static_cast<int>(treeTop) + 22, Color{160, 60, 70, 150});
    }
    for (int ci = 0; ci < kCustomSpecCount; ++ci)
    {
        int index = kCustomSpecBase + ci;
        const AircraftSpec& spec = GetAircraftSpec(index);
        Rectangle rect = GetCustomNodeRect(ci, screenWidth, screenHeight, treeScroll);
        if (rect.y + rect.height < treeTop || rect.y > viewportBottom) continue;

        bool unlocked = IsAircraftUnlocked(index, unlockedMask);
        bool isSelected = index == safeSelected;
        bool hovered = CheckCollisionPointRec(mouse, rect);
        float br = GetAircraftBattleRating(index);

        DrawCardFrame(rect, unlocked, isSelected, hovered, true, true, Color{226, 92, 104, 235});
        DrawAircraftSilhouette({rect.x + 6.0f, rect.y + 19.0f, rect.width - 12.0f, 27.0f}, spec,
                               Color{240, 190, 198, static_cast<unsigned char>(unlocked ? 225 : 165)});
        int x = static_cast<int>(rect.x) + 6;
        int nameFont = MeasureText(spec.name, 10) > static_cast<int>(rect.width) - 38 ? 9 : 10;
        DrawText(FitText(spec.name, nameFont, rect.width - 38.0f).c_str(), x, static_cast<int>(rect.y) + 5, nameFont,
                 unlocked ? RAYWHITE : Color{230, 186, 192, 255});
        DrawBattleRatingBadge(rect.x + rect.width - 32.0f, rect.y + 4.0f, br, 9, 29.0f, 15.0f);
        if (unlocked)
            DrawText("OWNED", x, static_cast<int>(rect.y + rect.height) - 18, 10, Color{116, 226, 140, 255});
        else
            DrawCostRow(rect.x + 7.0f, rect.y + rect.height - 18.0f, TextFormat("%d", kCustomVehicleCost[ci]), 2,
                        Color{255, 150, 162, 255});
        if (hovered)
        {
            tooltipShown = true;
            tipSpec = &spec;
            tipIndex = index;
            tipUnlocked = unlocked;
            tipResearchable = true;
            tipCustom = true;
            tipVariantOwner = -1;
        }
    }

    EndScissorMode();

    // Scrollbar
    float maxScroll = GetTechTreeMaxScroll(screenWidth, screenHeight);
    if (maxScroll > 1.0f)
    {
        float trackX = GetTechTreeWidth(screenWidth) - 9.0f;
        DrawRectangle(static_cast<int>(trackX), static_cast<int>(treeTop), 5, static_cast<int>(viewportHeight), Color{255, 255, 255, 26});
        float thumbHeight = std::max(32.0f, viewportHeight*viewportHeight/(viewportHeight + maxScroll));
        float thumbY = treeTop + (viewportHeight - thumbHeight)*(treeScroll/maxScroll);
        DrawRectangle(static_cast<int>(trackX), static_cast<int>(thumbY), 5, static_cast<int>(thumbHeight), Color{198, 170, 82, 210});
    }

    // ---- Selected aircraft sidebar: stats, armament, upgrades, ordnance. ----
    const ArmamentSpec& armament = selected.armament;
    Color nationColor = GetNationInterfaceColor(selected.nation);
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);

    DrawGlassPanel(sidebar, 0.045f, Color{nationColor.r, nationColor.g, nationColor.b, 185});
    DrawRectangle(static_cast<int>(sidebar.x) + 1, static_cast<int>(sidebar.y) + 1, 4, static_cast<int>(sidebar.height) - 2,
                  selectedUnlocked ? nationColor : Color{88, 93, 96, 255});

    int sideX = static_cast<int>(sidebar.x) + 18;
    int sideY = static_cast<int>(sidebar.y) + 12;
    int sideWidth = static_cast<int>(sidebar.width) - 36;

    DrawText(FitText(selected.name, 22, sidebar.width - 92.0f).c_str(), sideX, sideY, 22,
             selectedUnlocked ? RAYWHITE : Color{158, 166, 176, 255});
    DrawBattleRatingBadge(sidebar.x + sidebar.width - 62.0f, sidebar.y + 14.0f, selectedBr, 11, 46.0f, 20.0f);
    const char* identity = TextFormat("%s  |  %d  |  %s", GetNationName(selected.nation), selected.year, selected.role);
    DrawText(FitText(identity, 12, sidebar.width - 36.0f).c_str(), sideX, sideY + 26, 12, nationColor);
    const char* authenticity = selected.fictional ? "FICTIONAL ALT-HISTORY" : "HISTORICAL";
    DrawText(TextFormat("%s  |  %s  |  TIER %d", authenticity, selected.propulsion == PropulsionType::Jet ? "JET" : "PISTON", selected.tier),
             sideX, sideY + 42, 11, selected.fictional ? Color{230, 129, 59, 255} : Color{164, 176, 190, 220});

    DrawText("PERFORMANCE", sideX, sideY + 64, 11, kAmber);
    DrawMenuStatBar("SPEED", selected.speedFactor, sideX, sideY + 82, sideWidth, 0.75f, 2.45f);
    DrawMenuStatBar("AGILITY", selected.agilityFactor, sideX, sideY + 102, sideWidth, 0.78f, 1.25f);
    DrawMenuStatBar("ARMOR", selected.toughnessFactor, sideX, sideY + 122, sideWidth, 0.72f, 1.35f);
    DrawMenuStatBar("FIREPOWER", selected.firepowerFactor, sideX, sideY + 142, sideWidth, 0.6f, 1.9f);

    DrawText("ARMAMENT", sideX, sideY + 162, 11, kAmber);
    DrawText(FitText(armament.description, 12, static_cast<float>(sideWidth)).c_str(), sideX, sideY + 180, 12,
             Color{226, 212, 166, 240});
    int lineY = sideY + 198;
    if (armament.machineGunCount > 0)
    {
        DrawRectangle(sideX, lineY + 2, 4, 9, Color{235, 205, 120, 255});
        DrawText(TextFormat("MACHINE GUNS  %dx  %.0f rpm  %.0f m/s", armament.machineGunCount, armament.machineGunRpm, armament.machineGunSpeed),
                 sideX + 11, lineY, 11, Color{200, 210, 218, 232});
        lineY += 16;
    }
    if (armament.cannonCount > 0)
    {
        DrawRectangle(sideX, lineY + 2, 5, 9, Color{235, 150, 82, 255});
        DrawText(TextFormat("CANNON  %dx  %.0f rpm  %.0f m/s", armament.cannonCount, armament.cannonRpm, armament.cannonSpeed),
                 sideX + 11, lineY, 11, Color{200, 210, 218, 232});
        lineY += 16;
    }
    if (armament.missileCount > 0)
    {
        DrawRectangle(sideX, lineY + 3, 3, 8, Color{144, 205, 235, 255});
        DrawTriangle({static_cast<float>(sideX), static_cast<float>(lineY + 3)},
                     {static_cast<float>(sideX + 3), static_cast<float>(lineY + 3)},
                     {static_cast<float>(sideX + 1.5f), static_cast<float>(lineY)}, Color{144, 205, 235, 255});
        DrawText(TextFormat("MISSILES  %dx  range %.1f km  %.0f m/s", armament.missileCount, armament.missileRange/1000.0f, armament.missileSpeed),
                 sideX + 11, lineY, 11, Color{154, 212, 240, 238});
        lineY += 16;
    }
    if (armament.machineGunCount == 0 && armament.cannonCount == 0)
    {
        DrawText("No fixed guns - external gun pod only", sideX, lineY, 11, Color{200, 210, 218, 210});
    }

    // ---- Fighter upgrades workshop ----
    int upgradeY = sideY + 248;
    DrawText("FIGHTER UPGRADES", sideX, upgradeY, 11, kAmber);
    if (selectedUnlocked)
    {
        static const char* fighterNames[5] = {"ENGINE", "AIRFRAME", "WEAPONS", "TACTICS", "SHIELD"};
        int upgradeMask = AircraftUnlockBit(safeSelected);
        float cellWidth = (sideWidth - 8.0f)*0.5f;
        for (int line = 0; line < 5; ++line)
        {
            int gridX = line%2;
            int gridY = line/2;
            Rectangle cell = {static_cast<float>(sideX) + gridX*(cellWidth + 8.0f),
                              static_cast<float>(upgradeY + 18) + gridY*27.0f, cellWidth, 24.0f};
            if (line == 4) cell.width = sideWidth;
            s_fighterRects[line] = cell;
            int rx = static_cast<int>(cell.x);
            int ry = static_cast<int>(cell.y);
            int rw = static_cast<int>(cell.width);
            int fLevel = g_fighterUpgrades[upgradeMask][line];
            int fCost = GetFighterUpgradeCost(safeSelected, line);
            bool fMaxed = fLevel >= 3;
            bool fAffordable = !fMaxed && thunderMetal >= fCost;
            bool fHover = CheckCollisionPointRec(mouse, cell);
            DrawRectangleRounded(cell, 0.14f, 6, fHover && fAffordable ? Color{48, 58, 38, 240} : Color{26, 32, 34, 225});
            DrawRectangleRoundedLinesEx(cell, 0.14f, 6, 1.0f, fAffordable ? Color{142, 168, 100, 230} : Color{74, 84, 88, 190});
            DrawText(fighterNames[line], rx + 7, ry + 5, 10, fAffordable ? Color{232, 234, 212, 255} : Color{154, 160, 158, 240});
            for (int p = 0; p < 3; ++p)
                DrawRectangle(rx + 7 + p*11, ry + 16, 8, 4, p < fLevel ? Color{255, 200, 90, 255} : Color{58, 64, 66, 255});
            const char* fCostText = fMaxed ? "MAX" : TextFormat("%d", fCost);
            DrawText(fCostText, rx + rw - MeasureText(fCostText, 11) - 7, ry + 6, 11,
                     fMaxed ? Color{255, 200, 90, 255} : (fAffordable ? GOLD : Color{150, 118, 92, 235}));
        }
    }
    else
    {
        DrawText("UNLOCK THIS VEHICLE TO ACCESS UPGRADES", sideX, upgradeY + 22, 11, Color{142, 154, 168, 220});
        for (int line = 0; line < 5; ++line) s_fighterRects[line] = {};
    }

    // ---- Ordnance shop (account-wide stockpile, cloud-persisted) ----
    int ordnanceY = sideY + 356;
    DrawText("ORDNANCE", sideX, ordnanceY, 11, kAmber);
    {
        float cellWidth = (sideWidth - 8.0f)*0.5f;
        for (int line = 0; line < 2; ++line)
        {
            Rectangle cell = {static_cast<float>(sideX) + line*(cellWidth + 8.0f),
                              static_cast<float>(ordnanceY + 18), cellWidth, 26.0f};
            s_ordnanceRects[line] = cell;
            int rx = static_cast<int>(cell.x);
            int ry = static_cast<int>(cell.y);
            int rw = static_cast<int>(cell.width);
            bool bombs = line == 0;
            int stock = bombs ? g_ordnanceBombs : g_ordnanceRockets;
            int packSize = bombs ? kBombPackSize : kRocketPackSize;
            int cost = bombs ? kBombPackCost : kRocketPackCost;
            bool affordable = thunderMetal >= cost;
            bool hover = CheckCollisionPointRec(mouse, cell);
            DrawRectangleRounded(cell, 0.14f, 6, hover && affordable ? Color{56, 46, 30, 240} : Color{30, 28, 26, 225});
            DrawRectangleRoundedLinesEx(cell, 0.14f, 6, 1.0f, affordable ? Color{186, 148, 90, 230} : Color{84, 78, 68, 190});
            DrawText(TextFormat("%s x%d", bombs ? "BOMB" : "ROCKET", stock), rx + 7, ry + 4, 10,
                     stock > 0 ? Color{255, 202, 112, 255} : Color{152, 146, 134, 235});
            const char* costText = TextFormat("+%d / %d TM", packSize, cost);
            DrawText(costText, rx + rw - MeasureText(costText, 10) - 7, ry + 5, 10,
                     affordable ? GOLD : Color{150, 118, 88, 235});
        }
    }

    // ---- Research / status / LAN buttons near the bottom of the sidebar ----
    int variantOwner = AircraftVariantOwner(safeSelected);
    Rectangle researchButton = GetResearchButtonRect(screenWidth, screenHeight);
    bool researchHovered = CheckCollisionPointRec(mouse, researchButton);
    if (selectedUnlocked)
    {
        DrawText("MACHINE READY - OWNED", sideX, static_cast<int>(researchButton.y) - 22, 12, Color{116, 226, 140, 255});
        DrawRectangleRounded(researchButton, 0.16f, 8, Color{34, 48, 38, 235});
        DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.0f, Color{92, 132, 100, 200});
        const char* ownedText = "OWNED - READY TO BATTLE";
        DrawText(ownedText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(ownedText, 13)*0.5f),
                 static_cast<int>(researchButton.y) + 11, 13, Color{150, 196, 160, 255});
    }
    else if (variantOwner >= 0)
    {
        const char* ownerName = GetAircraftSpec(variantOwner).name;
        DrawText(FitText(TextFormat("VARIANT - INCLUDED WITH %s", ownerName), 12, sidebar.width - 36.0f).c_str(),
                 sideX, static_cast<int>(researchButton.y) - 22, 12, Color{156, 176, 206, 255});
        DrawRectangleRounded(researchButton, 0.16f, 8, Color{34, 40, 50, 230});
        DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.0f, Color{92, 104, 120, 200});
        const char* familyText = "FAMILY VARIANT";
        DrawText(familyText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(familyText, 13)*0.5f),
                 static_cast<int>(researchButton.y) + 11, 13, Color{156, 170, 190, 235});
    }
    else if (IsCustomVehicle(safeSelected))
    {
        int rdCost = kCustomVehicleCost[safeSelected - kCustomSpecBase];
        bool affordable = g_redDiamonds >= rdCost;
        DrawText(TextFormat("CUSTOM PRICE: %d RED DIAMONDS", rdCost),
                 sideX, static_cast<int>(researchButton.y) - 22, 12,
                 affordable ? Color{250, 130, 140, 255} : Color{224, 112, 86, 255});
        Color researchFill = affordable ? (researchHovered ? Color{150, 52, 60, 255} : Color{112, 36, 42, 255}) : Color{54, 58, 62, 225};
        DrawRectangleRounded(researchButton, 0.16f, 8, researchFill);
        DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.2f, affordable ? Color{236, 96, 110, 255} : Color{98, 102, 108, 200});
        const char* researchText = affordable ? "BUY CUSTOM" : "NOT ENOUGH RD";
        DrawText(researchText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(researchText, 15)*0.5f),
                 static_cast<int>(researchButton.y) + 10, 15, affordable ? RAYWHITE : Color{150, 154, 158, 255});
    }
    else
    {
        int cost = GetAircraftUnlockCost(selected);
        bool affordable = thunderMetal >= cost;
        bool parentReady = CanResearchAircraft(safeSelected, unlockedMask);
        if (!parentReady)
        {
            int pa = kAircraftTreeParent1[safeSelected];
            int pb = kAircraftTreeParent2[safeSelected];
            int needed = pa >= 0 ? pa : pb;
            const char* parentName = needed >= 0 ? GetAircraftSpec(needed).name : "the parent";
            DrawText(FitText(TextFormat("REQUIRES: %s", parentName), 12, sidebar.width - 36.0f).c_str(),
                     sideX, static_cast<int>(researchButton.y) - 22, 12, Color{224, 112, 86, 255});
            DrawRectangleRounded(researchButton, 0.16f, 8, Color{48, 50, 54, 225});
            DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.0f, Color{92, 96, 100, 200});
            const char* lockedText = "PARENT FIRST";
            DrawText(lockedText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(lockedText, 15)*0.5f),
                     static_cast<int>(researchButton.y) + 10, 15, Color{144, 148, 152, 255});
        }
        else
        {
            DrawText(TextFormat("RESEARCH COST: %d TM", cost),
                     sideX, static_cast<int>(researchButton.y) - 22, 12,
                     affordable ? GOLD : Color{224, 112, 86, 255});
            Color researchFill = affordable ? (researchHovered ? Color{152, 122, 46, 255} : Color{112, 88, 32, 255}) : Color{54, 58, 62, 225};
            DrawRectangleRounded(researchButton, 0.16f, 8, researchFill);
            DrawRectangleRoundedLinesEx(researchButton, 0.16f, 8, 1.2f, affordable ? kAmber : Color{98, 102, 108, 200});
            const char* researchText = affordable ? "RESEARCH" : "NOT ENOUGH TM";
            DrawText(researchText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(researchText, 15)*0.5f),
                     static_cast<int>(researchButton.y) + 10, 15, affordable ? RAYWHITE : Color{150, 154, 158, 255});
        }
    }

    if (selectedUnlocked)
    {
        Rectangle lanButton = GetLanTreeButtonRect(screenWidth, screenHeight);
        bool lanHovered = CheckCollisionPointRec(mouse, lanButton);
        DrawRectangleRounded(lanButton, 0.16f, 8, lanHovered ? Color{58, 96, 128, 240} : Color{34, 62, 90, 225});
        DrawRectangleRoundedLinesEx(lanButton, 0.16f, 8, 1.2f, Color{110, 170, 225, 230});
        const char* lanText = "LAN LOBBY";
        DrawText(lanText, static_cast<int>(lanButton.x + lanButton.width*0.5f - MeasureText(lanText, 15)*0.5f),
                 static_cast<int>(lanButton.y) + 11, 15, RAYWHITE);
    }

    DrawCrewLineupBar(screenWidth, screenHeight, selected.name, selectedBr, nationColor, selectedUnlocked, false);

    if (tooltipShown && tipSpec && tipIndex >= 0)
    {
        const char* action = "LOCKED";
        if (tipUnlocked) action = "OWNED - ENTER TO BATTLE";
        else if (tipVariantOwner >= 0) action = TextFormat("INCLUDED WITH %s", GetAircraftSpec(tipVariantOwner).name);
        else if (tipCustom)
        {
            int rdCost = kCustomVehicleCost[tipIndex - kCustomSpecBase];
            action = g_redDiamonds >= rdCost ? TextFormat("BUY CUSTOM - R  |  %d RD", rdCost) : TextFormat("NEED %d RD", rdCost);
        }
        else if (!tipResearchable) action = "LOCKED - RESEARCH PARENT FIRST";
        else
        {
            int cost = GetAircraftUnlockCost(*tipSpec);
            action = thunderMetal >= cost ? TextFormat("RESEARCH - R  |  %d TM", cost) : TextFormat("NEED %d TM", cost);
        }
        Color tipAccent = tipCustom ? Color{230, 92, 104, 255} : GetNationInterfaceColor(tipSpec->nation);
        const char* subLine = TextFormat("%s  |  %d  |  %s", GetNationName(tipSpec->nation), tipSpec->year, tipSpec->role);
        const char* line1 = TextFormat("Armament: %s", tipSpec->armament.description);
        const char* line2 = TextFormat("Speed %.0f km/h  |  Armour %d%%  |  Agility %.2f",
                                       tipSpec->speedFactor*320.0f, static_cast<int>(tipSpec->toughnessFactor*100.0f),
                                       tipSpec->agilityFactor);
        DrawTooltipBox(screenWidth, screenHeight, mouse, tipSpec->name, GetAircraftBattleRating(tipIndex),
                       tipAccent, subLine, line1, line2, action);
    }
}

void DrawLanLobby(int screenWidth, int screenHeight, const LanSession& lan, int selectedSpecIndex, bool choosingRole)
{
    Vector2 mouse = GetMousePosition();
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{8, 14, 24, 255}, Color{18, 32, 38, 255});
    DrawRectangle(0, 0, screenWidth, 86, Color{5, 10, 16, 200});

    const char* title = "LAN LOBBY";
    DrawText(title, screenWidth/2 - MeasureText(title, 36)/2, 24, 36, RAYWHITE);

    const AircraftSpec& spec = GetAircraftSpec(selectedSpecIndex);
    DrawText(TextFormat("Your aircraft: %s", spec.name), 30, 30, 18, GOLD);
    DrawText("Esc: back to tech tree", screenWidth - 230, 34, 14, Color{160, 170, 172, 200});

    if (choosingRole)
    {
        const char* subtitle = "Host a battle on this network, or join one by address";
        DrawText(subtitle, screenWidth/2 - MeasureText(subtitle, 19)/2, 130, 19, Color{200, 214, 216, 225});

        Rectangle hostButton = GetLanHostButtonRect(screenWidth, screenHeight);
        Rectangle joinButton = GetLanJoinButtonRect(screenWidth, screenHeight);
        bool hostHover = CheckCollisionPointRec(mouse, hostButton);
        bool joinHover = CheckCollisionPointRec(mouse, joinButton);

        DrawRectangleRounded(hostButton, 0.14f, 8, hostHover ? Color{64, 120, 74, 255} : Color{40, 88, 52, 255});
        DrawRectangleRoundedLines(hostButton, 0.14f, 8, Color{120, 220, 135, 255});
        DrawText("HOST GAME", static_cast<int>(hostButton.x + hostButton.width/2 - MeasureText("HOST GAME", 22)/2),
                 static_cast<int>(hostButton.y) + 14, 22, RAYWHITE);
        DrawText("others join you", static_cast<int>(hostButton.x + hostButton.width/2 - MeasureText("others join you", 13)/2),
                 static_cast<int>(hostButton.y) + 42, 13, Color{190, 220, 195, 220});

        DrawRectangleRounded(joinButton, 0.14f, 8, joinHover ? Color{58, 96, 128, 255} : Color{36, 66, 94, 255});
        DrawRectangleRoundedLines(joinButton, 0.14f, 8, Color{110, 170, 225, 255});
        DrawText("JOIN GAME", static_cast<int>(joinButton.x + joinButton.width/2 - MeasureText("JOIN GAME", 22)/2),
                 static_cast<int>(joinButton.y) + 14, 22, RAYWHITE);
        DrawText("connect to a host", static_cast<int>(joinButton.x + joinButton.width/2 - MeasureText("connect to a host", 13)/2),
                 static_cast<int>(joinButton.y) + 42, 13, Color{185, 205, 225, 220});

        if (lan.statusLine[0] != '\0')
            DrawText(lan.statusLine, screenWidth/2 - MeasureText(lan.statusLine, 16)/2, static_cast<int>(screenHeight*0.56f), 16, Color{230, 150, 90, 255});
        return;
    }

    if (!lan.isHost && lan.localNetId == 0)
    {
        // Join form: type the host's LAN address and connect.
        const char* prompt = "Enter host address (e.g. 192.168.1.20) and press CONNECT or Enter";
        DrawText(prompt, screenWidth/2 - MeasureText(prompt, 18)/2, 140, 18, Color{200, 214, 216, 225});

        Rectangle field = {screenWidth*0.5f - 240.0f, screenHeight*0.38f, 480.0f, 56.0f};
        DrawRectangleRounded(field, 0.1f, 8, Color{8, 14, 18, 255});
        DrawRectangleRoundedLines(field, 0.1f, 8, Color{110, 170, 225, 255});
        std::string shown = std::string(lan.joinBuffer) + "_";
        DrawText(shown.c_str(), static_cast<int>(field.x) + 18, static_cast<int>(field.y) + 16, 22, RAYWHITE);

        Rectangle connectButton = {screenWidth*0.5f - 130.0f, screenHeight*0.5f, 260.0f, 50.0f};
        bool connectHover = CheckCollisionPointRec(mouse, connectButton);
        DrawRectangleRounded(connectButton, 0.14f, 8, connectHover ? Color{58, 96, 128, 255} : Color{36, 66, 94, 255});
        DrawRectangleRoundedLines(connectButton, 0.14f, 8, Color{110, 170, 225, 255});
        DrawText("CONNECT", static_cast<int>(connectButton.x + connectButton.width/2 - MeasureText("CONNECT", 20)/2),
                 static_cast<int>(connectButton.y) + 13, 20, RAYWHITE);

        if (lan.statusLine[0] != '\0')
            DrawText(lan.statusLine, screenWidth/2 - MeasureText(lan.statusLine, 16)/2, static_cast<int>(screenHeight*0.62f), 16, Color{230, 150, 90, 255});
        return;
    }

    // Waiting room / host room: list players.
    const char* roomTitle = lan.isHost ? "PILOTS IN LOBBY" : "WAITING FOR HOST TO START";
    DrawText(roomTitle, screenWidth/2 - MeasureText(roomTitle, 22)/2, 128, 22, RAYWHITE);

    float panelWidth = std::min(520.0f, screenWidth*0.5f);
    Rectangle panel = {screenWidth*0.5f - panelWidth*0.5f, 170.0f, panelWidth, 66.0f*kMaxLanPlayers + 20.0f};
    DrawRectangleRounded(panel, 0.06f, 8, Color{8, 14, 20, 228});
    DrawRectangleRoundedLines(panel, 0.06f, 8, Color{90, 108, 112, 255});

    int row = 0;
    auto drawRow = [&](uint8_t netId, int rowSpec, bool isSelf)
    {
        int y = 190 + row*66;
        const AircraftSpec& rowAircraft = GetAircraftSpec(rowSpec);
        const char* idText = TextFormat("P%d", netId);
        DrawText(idText, static_cast<int>(panel.x) + 26, y, 20, GOLD);
        // Golden #OWNER badge for the owner's row: the local row uses the
        // account flags directly, remote rows use the identity from their join.
        bool rowOwner = isSelf ? IsOwnerAccount() : false;
        if (!rowOwner && !isSelf)
        {
            for (const LanPeer& peer : lan.peers)
            {
                if (peer.netId == netId && LanPeerIsOwner(peer)) { rowOwner = true; break; }
            }
        }
        // The badge sits under the net id where the row is otherwise empty.
        if (rowOwner) DrawOwnerBadge(static_cast<int>(panel.x) + 26, y + 26, 12);
        DrawText(rowAircraft.name, static_cast<int>(panel.x) + 90, y, 19, RAYWHITE);
        DrawText(GetNationName(rowAircraft.nation), static_cast<int>(panel.x) + 90, y + 26, 13,
                 GetNationInterfaceColor(rowAircraft.nation));
        if (isSelf) DrawText("YOU", static_cast<int>(panel.x + panel.width) - 70, y + 8, 15, Color{120, 230, 140, 255});
        ++row;
    };
    if (lan.lastLobby.playerCount > 0)
    {
        for (int i = 0; i < lan.lastLobby.playerCount; ++i)
        {
            drawRow(lan.lastLobby.players[i].netId, lan.lastLobby.players[i].specIndex,
                    lan.lastLobby.players[i].netId == lan.localNetId);
        }
    }
    else
    {
        drawRow(lan.localNetId, lan.localSpecIndex, true);
    }

    if (lan.isHost)
    {
        // AI opposition is optional in multiplayer.
        Rectangle aiToggle = GetLanAiToggleRect(screenWidth, screenHeight);
        bool aiHover = CheckCollisionPointRec(mouse, aiToggle);
        DrawRectangleRounded(aiToggle, 0.14f, 8, aiHover ? Color{46, 62, 66, 255} : Color{28, 38, 42, 255});
        DrawRectangleRoundedLines(aiToggle, 0.14f, 8, Color{110, 130, 132, 255});
        DrawText(TextFormat("AI OPPOSITION: %s", lan.aiEnabled ? "ON" : "OFF"),
                 static_cast<int>(aiToggle.x + aiToggle.width/2 - MeasureText("AI OPPOSITION: OFF", 17)/2),
                 static_cast<int>(aiToggle.y) + 11, 17, lan.aiEnabled ? Color{150, 230, 160, 255} : Color{190, 130, 110, 255});

        Rectangle startButton = GetLanStartButtonRect(screenWidth, screenHeight);
        bool startHover = CheckCollisionPointRec(mouse, startButton);
        DrawRectangleRounded(startButton, 0.14f, 8, startHover ? Color{64, 120, 74, 255} : Color{40, 88, 52, 255});
        DrawRectangleRoundedLines(startButton, 0.14f, 8, Color{120, 220, 135, 255});
        const char* startText = lan.aiEnabled ? "START BATTLE" : "START (FREE-FOR-ALL)";
        DrawText(startText, static_cast<int>(startButton.x + startButton.width/2 - MeasureText(startText, 21)/2),
                 static_cast<int>(startButton.y) + 15, 21, RAYWHITE);

        const char* hint = lan.aiEnabled
            ? "Co-op: every pilot fights on the same side against the AI wave"
            : "No AI: every pilot fights every other pilot";
        DrawText(hint, screenWidth/2 - MeasureText(hint, 15)/2, static_cast<int>(screenHeight*0.86f), 15, Color{170, 184, 186, 210});
    }
    else
    {
        const char* waitText = "The host starts the battle for everyone";
        DrawText(waitText, screenWidth/2 - MeasureText(waitText, 17)/2, static_cast<int>(screenHeight*0.72f), 17, Color{200, 214, 216, 225});
    }

    if (lan.statusLine[0] != '\0')
        DrawText(lan.statusLine, screenWidth/2 - MeasureText(lan.statusLine, 16)/2, screenHeight - 60, 16, Color{230, 150, 90, 255});
}



void DrawTankDebriefMenu(int screenWidth, int screenHeight, const Tank& playerTank, int sortieKills, int sortieMetal, int thunderMetal, bool multiplayer)
{
    Vector2 mouse = GetMousePosition();
    const TankSpec& spec = GetTankSpec(playerTank.specIndex);
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{16, 12, 8, 255}, Color{30, 28, 22, 255});
    DrawRectangle(0, 0, screenWidth, 86, Color{10, 8, 6, 215});

    const char* title = "TANK DESTROYED";
    DrawText(title, screenWidth/2 - MeasureText(title, 38)/2, 22, 38, RED);

    const char* tankLine = TextFormat("%s  |  %s", spec.name, GetNationName(spec.nation));
    DrawText(tankLine, screenWidth/2 - MeasureText(tankLine, 22)/2, 112, 22, GOLD);

    const char* outcome = "Your tank was knocked out. The crew bailed and the recovery teams will drag the hulk home.";
    DrawText(outcome, screenWidth/2 - MeasureText(outcome, 17)/2, 154, 17, Color{220, 220, 215, 225});

    float panelWidth = std::min(620.0f, screenWidth*0.56f);
    Rectangle panel = {screenWidth*0.5f - panelWidth*0.5f, screenHeight*0.29f, panelWidth, 210.0f};
    DrawRectangleRounded(panel, 0.08f, 8, Color{14, 12, 8, 228});
    DrawRectangleRoundedLines(panel, 0.08f, 8, Color{118, 100, 72, 255});

    int x = static_cast<int>(panel.x) + 34;
    int y = static_cast<int>(panel.y) + 28;
    DrawText("BATTLE DEBRIEF", x, y, 20, RAYWHITE);
    DrawText(TextFormat("Enemy armour destroyed: %d", sortieKills), x, y + 44, 18, sortieKills > 0 ? Color{120, 220, 130, 255} : RAYWHITE);
    DrawText(TextFormat("Thunder Metal earned: +%d TM", sortieMetal), x, y + 76, 18, GOLD);
    DrawText(TextFormat("Thunder Metal balance: %d TM", thunderMetal), x, y + 108, 18, GOLD);
    DrawText("Return to HQ to choose or unlock another vehicle.", x, y + 150, 16, Color{190, 202, 205, 225});

    Rectangle hqButton = GetHqButtonRect(screenWidth, screenHeight);
    Rectangle retryButton = GetRetryButtonRect(screenWidth, screenHeight);
    bool hqHover = CheckCollisionPointRec(mouse, hqButton);
    bool retryHover = !multiplayer && CheckCollisionPointRec(mouse, retryButton);
    DrawRectangleRounded(hqButton, 0.14f, 8, hqHover ? Color{60, 70, 50, 250} : Color{30, 36, 24, 240});
    DrawRectangleRoundedLines(hqButton, 0.14f, 8, hqHover ? GOLD : Color{120, 110, 90, 255});
    DrawText("HQ", static_cast<int>(hqButton.x + hqButton.width/2 - MeasureText("HQ", 20)/2), static_cast<int>(hqButton.y + 12), 20, RAYWHITE);
    DrawRectangleRounded(retryButton, 0.14f, 8, multiplayer ? Color{22, 22, 20, 240} : (retryHover ? Color{60, 70, 50, 250} : Color{30, 36, 24, 240}));
    DrawRectangleRoundedLines(retryButton, 0.14f, 8, retryHover ? GOLD : Color{120, 110, 90, 255});
    const char* retryText = multiplayer ? "NO LOCAL RETRY" : "RETRY";
    DrawText(retryText, static_cast<int>(retryButton.x + retryButton.width/2 - MeasureText(retryText, 20)/2), static_cast<int>(retryButton.y + 12), 20,
             multiplayer ? Color{130, 122, 105, 255} : RAYWHITE);
}



void DrawDebriefMenu(int screenWidth, int screenHeight, const Aircraft& player, int sortieKills, int sortieMetal, int thunderMetal, bool multiplayer)
{
    Vector2 mouse = GetMousePosition();
    const AircraftSpec& spec = GetAircraftSpec(player.specIndex);
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{18, 10, 13, 255}, Color{30, 35, 42, 255});
    DrawRectangle(0, 0, screenWidth, 86, Color{8, 8, 12, 215});

    const char* title = player.crashed ? "AIRCRAFT CRASHED" : "AIRCRAFT LOST";
    DrawText(title, screenWidth/2 - MeasureText(title, 38)/2, 22, 38, RED);

    const char* aircraftLine = TextFormat("%s  |  %s", spec.name, GetNationName(spec.nation));
    DrawText(aircraftLine, screenWidth/2 - MeasureText(aircraftLine, 22)/2, 112, 22, GOLD);

    const char* outcome = player.crashed
        ? "Your aircraft hit the ground. Ground crew recovered what remained of the machine."
        : "Your aircraft suffered catastrophic damage and could no longer remain controlled.";
    DrawText(outcome, screenWidth/2 - MeasureText(outcome, 17)/2, 154, 17, Color{220, 220, 215, 225});

    float panelWidth = std::min(620.0f, screenWidth*0.56f);
    Rectangle panel = {screenWidth*0.5f - panelWidth*0.5f, screenHeight*0.29f, panelWidth, 210.0f};
    DrawRectangleRounded(panel, 0.08f, 8, Color{8, 14, 20, 228});
    DrawRectangleRoundedLines(panel, 0.08f, 8, Color{118, 82, 72, 255});

    int x = static_cast<int>(panel.x) + 34;
    int y = static_cast<int>(panel.y) + 28;
    DrawText("SORTIE DEBRIEF", x, y, 20, RAYWHITE);
    DrawText(TextFormat("Enemy aircraft destroyed: %d", sortieKills), x, y + 44, 18, sortieKills > 0 ? Color{120, 220, 130, 255} : RAYWHITE);
    DrawText(TextFormat("Thunder Metal earned: +%d TM", sortieMetal), x, y + 76, 18, GOLD);
    DrawText(TextFormat("Thunder Metal balance: %d TM", thunderMetal), x, y + 108, 18, GOLD);
    DrawText("Return to HQ to choose or unlock another aircraft.", x, y + 150, 16, Color{190, 202, 205, 225});

    Rectangle hqButton = GetHqButtonRect(screenWidth, screenHeight);
    Rectangle retryButton = GetRetryButtonRect(screenWidth, screenHeight);
    bool hqHover = CheckCollisionPointRec(mouse, hqButton);
    bool retryHover = !multiplayer && CheckCollisionPointRec(mouse, retryButton);

    DrawRectangleRounded(hqButton, 0.14f, 8, hqHover ? Color{69, 127, 83, 255} : Color{42, 88, 58, 255});
    DrawRectangleRoundedLines(hqButton, 0.14f, 8, Color{117, 215, 130, 255});
    const char* hqText = "RETURN TO HQ";
    DrawText(hqText, static_cast<int>(hqButton.x + hqButton.width*0.5f - MeasureText(hqText, 20)*0.5f), static_cast<int>(hqButton.y) + 14, 20, RAYWHITE);

    DrawRectangleRounded(retryButton, 0.14f, 8, multiplayer ? Color{32, 34, 34, 255} : (retryHover ? Color{103, 91, 55, 255} : Color{75, 65, 42, 255}));
    DrawRectangleRoundedLines(retryButton, 0.14f, 8, multiplayer ? Color{92, 88, 76, 255} : Color{211, 174, 82, 255});
    const char* retryText = multiplayer ? "NO LOCAL RETRY IN MULTIPLAYER" : "RETRY SAME AIRCRAFT";
    DrawText(retryText, static_cast<int>(retryButton.x + retryButton.width*0.5f - MeasureText(retryText, 18)*0.5f), static_cast<int>(retryButton.y) + 15, 18,
             multiplayer ? Color{145, 138, 118, 255} : RAYWHITE);

    const char* keyHint = multiplayer ? "Enter: HQ  |  local retry disabled in multiplayer" : "Enter: HQ  |  R: retry";
    DrawText(keyHint, screenWidth/2 - MeasureText(keyHint, 16)/2,
             static_cast<int>(screenHeight*0.72f) + 66, 16, Color{188, 195, 197, 210});
}




// The upgrade rows live at the bottom of the left dossier panel — one button
// per line, shared geometry between drawing and click-testing.
Rectangle GetUpgradeButtonRect(int screenWidth, int screenHeight, int line)
{
    int panelW = static_cast<int>(screenWidth*0.40f);
    int topY = 150;
    float lx = screenWidth*0.5f - panelW - 14.0f;
    int panelH = static_cast<int>(screenHeight*0.62f);
    float rowY = static_cast<float>(topY + panelH) - 4*40.0f - 14.0f + line*40.0f;
    return {lx + 16.0f, rowY, static_cast<float>(panelW) - 32.0f, 34.0f};
}

Rectangle GetFighterUpgradeButtonRect(int screenWidth, int screenHeight, int line)
{
    (void)screenWidth;
    (void)screenHeight;
    if (line < 0 || line > 4) return {};
    return s_fighterRects[line];
}

Rectangle GetOrdnanceButtonRect(int screenWidth, int screenHeight, int line)
{
    (void)screenWidth;
    (void)screenHeight;
    if (line < 0 || line > 1) return {};
    return s_ordnanceRects[line];
}

// The pre-battle lobby: the last screen before the shooting starts. Left panel
// is your machine's full dossier plus the thunder-metal upgrade workshop,
// right panel is everything intelligence knows about the opposition and the
// ground you'll fight over. ENTER deploys.
void DrawTankLobby(int screenWidth, int screenHeight, int playerSpecIndex, Nation playerNation, int thunderMetal)
{
    const TankSpec& spec = GetTankSpec(playerSpecIndex);

    // The launcher's battlefield identity: charcoal depth, ember glow rising
    // from below, drifting sparks behind the briefing panels.
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{8, 8, 10, 255}, Color{28, 17, 10, 255});
    DrawRectangleGradientV(0, static_cast<int>(screenHeight*0.68f), screenWidth, static_cast<int>(screenHeight*0.32f), Color{0, 0, 0, 0}, Color{88, 37, 8, 58});
    DrawMenuEmbers(screenWidth, screenHeight);

    DrawText("DEPLOYMENT BRIEFING", screenWidth/2 - MeasureText("DEPLOYMENT BRIEFING", 44)/2 + 2, 44, 44, Color{0, 0, 0, 160});
    DrawText("DEPLOYMENT BRIEFING", screenWidth/2 - MeasureText("DEPLOYMENT BRIEFING", 44)/2, 42, 44, Color{232, 214, 178, 255});
    DrawText("Bocage country, Normandy - dawn, light haze", screenWidth/2 - MeasureText("Bocage country, Normandy - dawn, light haze", 18)/2, 96, 18, Color{150, 146, 132, 255});

    int panelW = static_cast<int>(screenWidth*0.40f);
    int panelH = static_cast<int>(screenHeight*0.62f);
    int topY = 150;

    // ---- Left: your machine ----
    Rectangle left = {screenWidth*0.5f - panelW - 14.0f, static_cast<float>(topY), static_cast<float>(panelW), static_cast<float>(panelH)};
    DrawRectangleRec(left, {24, 28, 22, 235});
    DrawRectangleLinesEx(left, 2.0f, {86, 96, 66, 255});
    int lx = static_cast<int>(left.x) + 26;
    int ly = static_cast<int>(left.y) + 22;
    DrawText("YOUR MACHINE", lx, ly, 15, Color{150, 146, 132, 255}); ly += 26;
    DrawText(spec.name, lx, ly, 32, Color{238, 232, 214, 255}); ly += 40;
    DrawText(TextFormat("%s   |   Tier %d   |   %d", GetNationName(playerNation), spec.tier, spec.year), lx, ly, 17, Color{170, 190, 140, 255}); ly += 44;

    auto statLine = [&](const char* label, const char* value, Color vc) {
        DrawText(label, lx, ly, 16, Color{150, 146, 132, 255});
        DrawText(value, lx + 282, ly, 16, vc);
        ly += 26;
    };
    statLine("ARMOUR F/S/R", TextFormat("%.0f / %.0f / %.0f mm", spec.armor.hullFront, spec.armor.hullSide, spec.armor.hullRear), Color{215, 210, 195, 255});
    statLine("TURRET F/S", TextFormat("%.0f / %.0f mm", spec.armor.turretFront, spec.armor.turretSide), Color{215, 210, 195, 255});
    statLine("GUN penetration", TextFormat("%.0f mm AP", spec.gun.penetration), Color{255, 205, 130, 255});
    statLine("RELOAD", TextFormat("%.1f s", spec.gun.reloadTime), Color{215, 210, 195, 255});
    statLine("SPEED", TextFormat("%.0f km/h", spec.maxSpeed*3.6f), Color{215, 210, 195, 255});
    statLine("CREW SURVIVABILITY", TextFormat("%d RRW", spec.rrw), Color{215, 210, 195, 255});
    ly += 12;
    // Armour anatomy diagram: the tank's real protection values painted as a
    // heat map over a front silhouette and a flank silhouette — green holds,
    // amber is a gamble, red is a wound. The classic weak strips (lower
    // glacis, mantlet ring) use this machine's actual multipliers, so the
    // picture is the truth rather than a generic poster.
    {
        auto armourColor = [&](float mm) {
            float t = std::clamp(mm/450.0f, 0.0f, 1.0f);
            if (t < 0.5f) return Color{static_cast<unsigned char>(200 + 30*(1.0f - t*2.0f)), static_cast<unsigned char>(60 + 140*t*2.0f), 60, 255};
            return Color{static_cast<unsigned char>(230 - 180*(t - 0.5f)*2.0f), 200, static_cast<unsigned char>(60 + 60*(t - 0.5f)*2.0f), 255};
        };
        int dx = lx;
        int dy = ly + 6;
        DrawText("ARMOUR ANATOMY", dx, dy, 13, Color{150, 146, 132, 255});
        dy += 20;
        // Front silhouette: upper glacis, lower glacis (weak strip), turret
        // face, mantlet zone — schematic but proportioned like the machine.
        float scale = 1.0f;
        int fw = static_cast<int>(110*scale);
        int hullH = 46;
        int turH = 26;
        // hull upper
        DrawRectangle(dx, dy + turH + 8, fw, hullH - 16, armourColor(spec.armor.hullFront));
        // lower glacis — the weak strip
        DrawRectangle(dx, dy + turH + 8 + hullH - 16, fw, 12, armourColor(spec.armor.hullFront*spec.weakGlacis));
        // turret face
        int turW = fw*2/3;
        int turX = dx + (fw - turW)/2;
        DrawRectangle(turX, dy, turW, turH, armourColor(spec.armor.turretFront));
        // mantlet — the centre wound
        int manW = turW/3;
        DrawRectangle(turX + (turW - manW)/2, dy + 4, manW, turH - 8, armourColor(spec.armor.turretFront*spec.weakMantlet));
        // gun barrel hint
        DrawRectangle(dx + fw/2 - 2, dy - 16, 4, 18, Color{90, 92, 84, 255});
        DrawText("FRONT", dx, dy + turH + hullH + 18, 11, Color{130, 126, 114, 255});

        // Flank silhouette beside it: hull side, turret side, rear quarter.
        int sx = dx + fw + 26;
        DrawRectangle(sx, dy + turH + 8, fw, hullH - 12, armourColor(spec.armor.hullSide));
        DrawRectangle(sx + fw/5, dy, turW, turH, armourColor(spec.armor.turretSide));
        // track run visual
        DrawRectangle(sx, dy + turH + hullH + 4, fw, 8, Color{52, 50, 44, 255});
        // engine deck rear — thin and fire-prone
        DrawRectangle(sx + fw - 12, dy + turH + 8, 12, hullH - 12, armourColor(spec.armor.hullRear));
        DrawText("FLANK / REAR", sx, dy + turH + hullH + 18, 11, Color{130, 126, 114, 255});
        ly = dy + turH + hullH + 36;
    }
    DrawText("green holds - amber gambles - red is a wound", lx, ly, 12, Color{120, 116, 104, 255});

    // ---- Thunder-metal workshop: four upgrade lines, three levels each.
    // This is the whole point of the economy — a maxed machine is a different
    // animal: hardened plate, tuned shells, elite crew, proper camo.
    {
        static const char* names[4] = {"ARMOUR", "SHELLS", "CREW", "CAMO"};
        static const char* blurb[4] = {
            "+20% effective armour per level",
            "+15% penetration, +10% damage per level",
            "-12% reload, +20% turret drive per level",
            "enemies lay onto you 30% slower per level",
        };
        Vector2 mpos = GetMousePosition();
        for (int line = 0; line < 4; ++line)
        {
            Rectangle row = GetUpgradeButtonRect(screenWidth, screenHeight, line);
            int level = g_tankUpgrades[TankUnlockBit(playerSpecIndex)][line];
            int cost = GetTankUpgradeCost(playerSpecIndex, line);
            bool maxed = level >= 3;
            bool affordable = !maxed && thunderMetal >= cost;
            bool hover = CheckCollisionPointRec(mpos, row);
            DrawRectangleRec(row, hover && affordable ? Color{52, 58, 38, 255} : Color{30, 34, 26, 255});
            DrawRectangleLinesEx(row, 1.0f, affordable ? Color{150, 170, 100, 255} : Color{80, 84, 70, 255});
            int rx2 = static_cast<int>(row.x) + 10;
            int ry2 = static_cast<int>(row.y) + 4;
            DrawText(names[line], rx2, ry2, 15, affordable ? Color{230, 230, 205, 255} : Color{150, 150, 140, 255});
            DrawText(blurb[line], rx2 + 74, ry2 + 1, 11, Color{130, 128, 116, 255});
            // level pips
            for (int p = 0; p < 3; ++p)
                DrawRectangle(rx2 + 74 + p*16, ry2 + 16, 12, 5, p < level ? Color{255, 200, 90, 255} : Color{64, 64, 58, 255});
            const char* costText = maxed ? "MAX" : TextFormat("%d TM", cost);
            DrawText(costText, static_cast<int>(row.x + row.width) - MeasureText(costText, 14) - 10, ry2 + 6, 14,
                     maxed ? Color{255, 200, 90, 255} : (affordable ? GOLD : Color{150, 110, 80, 255}));
        }
    }

    // ---- Right: the opposition + the ground ----
    Rectangle right = {screenWidth*0.5f + 14.0f, static_cast<float>(topY), static_cast<float>(panelW), static_cast<float>(panelH)};
    DrawRectangleRec(right, {24, 24, 28, 235});
    DrawRectangleLinesEx(right, 2.0f, {96, 76, 66, 255});
    int rx = static_cast<int>(right.x) + 26;
    int ry = static_cast<int>(right.y) + 22;
    DrawText("OPERATION", rx, ry, 15, Color{150, 146, 132, 255}); ry += 26;

    if (g_ffaMode)
    {
        DrawText("FREE-FOR-ALL", rx, ry, 30, Color{255, 120, 100, 255}); ry += 40;
        DrawText("No teams. No allies. Twelve machines of every nation", rx, ry, 16, Color{215, 210, 195, 255}); ry += 22;
        DrawText("and every tier, and every one of them hunting you.", rx, ry, 16, Color{215, 210, 195, 255}); ry += 34;
    }
    else
    {
        int enemyNation = ResolveEnemyNation(playerNation);
        const char* tierText = g_enemyTierOffset == 0 ? "EQUAL TIER - a fair fight" :
                               g_enemyTierOffset == -1 ? "WEAKER - they are outgunned" : "MUCH WEAKER - target practice";
        DrawText(TextFormat("ENEMY: %s", GetNationName(static_cast<Nation>(enemyNation))), rx, ry, 26, Color{255, 150, 120, 255}); ry += 36;
        DrawText(tierText, rx, ry, 16, Color{255, 205, 130, 255}); ry += 26;
        DrawText("8 machines in the first assault, reinforced in waves", rx, ry, 16, Color{215, 210, 195, 255}); ry += 22;
        DrawText("whenever their numbers thin. 5 allied wingmen on your line.", rx, ry, 16, Color{215, 210, 195, 255}); ry += 30;
    }

    DrawText("THE GROUND", rx, ry, 15, Color{150, 146, 132, 255}); ry += 24;
    DrawText("A farming village at the crossroads, a second hamlet north.", rx, ry, 15, Color{200, 195, 182, 255}); ry += 21;
    DrawText("Hedgehog lines guard the northern approach. Burnt-out wrecks", rx, ry, 15, Color{200, 195, 182, 255}); ry += 21;
    DrawText("from the last offensive are hard cover. Woodland on both flanks", rx, ry, 15, Color{200, 195, 182, 255}); ry += 21;
    DrawText("conceals flanking moves. Houses stop shells; groves only hide you.", rx, ry, 15, Color{200, 195, 182, 255}); ry += 30;

    DrawText("W/S drive  A/D steer  mouse turret  LMB cannon  SPACE mg", rx, ry, 14, Color{140, 136, 122, 255}); ry += 20;
    DrawText("1/2/3 shells  V gunner sight", rx, ry, 14, Color{140, 136, 122, 255});

    // ---- Deploy bar ----
    int btnW = 320, btnH = 56;
    Rectangle btn = {screenWidth*0.5f - btnW*0.5f, static_cast<float>(screenHeight) - 108.0f, static_cast<float>(btnW), static_cast<float>(btnH)};
    bool hover = CheckCollisionPointRec(GetMousePosition(), btn);
    DrawRectangleRec(btn, hover ? Color{96, 130, 62, 255} : Color{72, 100, 48, 255});
    DrawRectangleLinesEx(btn, 2.0f, {170, 200, 120, 255});
    const char* deployText = "DEPLOY  [ENTER]";
    DrawText(deployText, static_cast<int>(btn.x) + btnW/2 - MeasureText(deployText, 24)/2, static_cast<int>(btn.y) + 16, 24, Color{240, 245, 225, 255});
    const char* backText = "ESC - back to the hangar";
    DrawText(backText, screenWidth/2 - MeasureText(backText, 15)/2, static_cast<int>(btn.y) + btnH + 12, 15, Color{120, 116, 104, 255});
}
