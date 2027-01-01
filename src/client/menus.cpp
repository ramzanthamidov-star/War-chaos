#include "../shared/gamedata.h"


float GetTechTreeTop(int screenHeight)
{
    return std::max(106.0f, screenHeight*0.15f);
}



float GetTechTreeViewportBottom(int screenHeight)
{
    return static_cast<float>(screenHeight) - 42.0f;
}



float GetTechTreeWidth(int screenWidth)
{
    return screenWidth*0.655f;
}



Rectangle GetTechSidebarRect(int screenWidth, int screenHeight)
{
    float x = GetTechTreeWidth(screenWidth) + 12.0f;
    float top = std::max(100.0f, screenHeight*0.142f);
    return {x, top, screenWidth - x - 14.0f, screenHeight - top - 14.0f};
}



float GetTechNodeStep(int screenHeight)
{
    return std::max(82.0f, screenHeight*0.096f);
}



float GetTechNodeHeight(int screenHeight)
{
    return GetTechNodeStep(screenHeight) - 9.0f;
}



float GetTechTreeMaxScroll(int screenWidth, int screenHeight)
{
    (void)screenWidth;
    float viewportHeight = GetTechTreeViewportBottom(screenHeight) - GetTechTreeTop(screenHeight);
    // Content runs past the nation rows: five rows of gap, then the custom line.
    float contentHeight = 26.0f*GetTechNodeStep(screenHeight);
    return std::max(0.0f, contentHeight - viewportHeight + 8.0f);
}

// The custom line: one horizontal row of small cards five rows below the
// tree proper. These are the Red Diamond machines — variants of tree
// aircraft, priced on an increasing ladder.
Rectangle GetCustomNodeRect(int customIndex, int screenWidth, int screenHeight, float scroll)
{
    float treeWidth = GetTechTreeWidth(screenWidth);
    float marginX = std::max(20.0f, treeWidth*0.03f);
    int count = kCustomSpecCount;
    float spacing = 10.0f;
    float cardWidth = (treeWidth - marginX*2.0f - spacing*(count - 1))/count;
    float top = GetTechTreeTop(screenHeight);
    float step = GetTechNodeStep(screenHeight);
    return {
        marginX + customIndex*(cardWidth + spacing),
        top + 25.0f*step - scroll,
        cardWidth,
        GetTechNodeHeight(screenHeight)*0.86f
    };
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




// Armour picker: a linear year-ordered list per nation. Tanks are short trees
// (five or six machines), so a list serves better than the aircraft graph.
// Tank tree lanes: consecutive rows cross between three lanes so the tree
// reads as intertwining development branches, like the aircraft tree.
int GetTankNodeLane(int row)
{
    constexpr int lanes[] = {1, 0, 2, 1, 2, 0, 1, 2, 0, 1, 2, 1, 0, 2, 1, 0};
    return lanes[row%16];
}



Rectangle GetTankRowRect(int row, int screenWidth, int screenHeight, float scroll)
{
    (void)screenHeight;
    float width = 430.0f;
    float height = 76.0f;
    float gap = 13.0f;
    float treeWidth = screenWidth - 360.0f;
    float marginX = 30.0f;
    float laneSpacing = (treeWidth - marginX*2.0f - width)/2.0f;
    int lane = GetTankNodeLane(row);
    return {marginX + lane*laneSpacing, 104.0f + row*(height + gap) - scroll, width, height};
}



float GetTankTreeMaxScroll(int screenWidth, int screenHeight)
{
    (void)screenWidth;
    float contentBottom = 104.0f + 16.0f*(76.0f + 13.0f);
    float viewportBottom = static_cast<float>(screenHeight) - 96.0f;
    return std::max(0.0f, contentBottom - viewportBottom + 18.0f);
}



Rectangle GetClassTabRect(int tab, int screenWidth)
{
    return {screenWidth*0.5f - 218.0f + tab*224.0f, 108.0f, 212.0f, 40.0f};
}



void DrawTankSelectMenu(int screenWidth, int screenHeight, Nation nation, int selectedRow, int thunderMetal, unsigned long long tankMask, float scroll)
{
    Vector2 mouse = GetMousePosition();
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{14, 18, 12, 255}, Color{30, 34, 22, 255});
    DrawRectangle(0, 0, screenWidth, 96, Color{8, 10, 6, 190});

    const char* title = TextFormat("%s TANK FORCES", GetNationName(nation));
    DrawText(title, screenWidth/2 - MeasureText(title, 34)/2, 16, 34, RAYWHITE);
    DrawText(TextFormat("THUNDER METAL: %d", thunderMetal), screenWidth - 265, 32, 18, GOLD);
    const char* subtitle = "The armour tech tree, 1939-1960. Armour in mm front/side/rear, gun penetration at 500m. Front is not side is not rear.";
    DrawText(subtitle, screenWidth/2 - MeasureText(subtitle, 15)/2, 62, 15, Color{205, 210, 195, 220});

    int base = GetTankNationBase(nation);
    int count = GetTankNationCount(nation);
    Color nationColor = GetNationInterfaceColor(nation);

    // The tree: intertwined development branches across three lanes, earliest
    // at the top, each machine linked to its successor by a research line that
    // visibly crosses the lanes — the same braided structure as the aircraft tree.
    float cardHeight = 76.0f;

    int clipY = 98;
    int clipHeight = std::max(0, screenHeight - clipY - 88);
    BeginScissorMode(0, clipY, screenWidth, clipHeight);

    // Research lines first, behind the cards — connecting lane centres, so
    // progress physically weaves between the branches.
    for (int row = 0; row < count - 1; ++row)
    {
        Rectangle r1 = GetTankRowRect(row, screenWidth, screenHeight, scroll);
        Rectangle r2 = GetTankRowRect(row + 1, screenWidth, screenHeight, scroll);
        float x1 = r1.x + r1.width*0.5f;
        float x2 = r2.x + r2.width*0.5f;
        float y1 = r1.y + cardHeight;
        float y2 = r2.y;
        int specIndex = base + row + 1;
        bool nextUnlocked = IsTankUnlocked(specIndex, tankMask);
        Color lineColor = nextUnlocked ? Color{120, 190, 120, 200} : Color{110, 105, 90, 140};
        float midY = (y1 + y2)*0.5f;
        DrawLineEx({x1, y1}, {x1, midY}, 3.0f, lineColor);
        DrawLineEx({x1, midY}, {x2, midY}, 3.0f, lineColor);
        DrawLineEx({x2, midY}, {x2, y2}, 3.0f, lineColor);
        DrawTriangle({x2 - 6.0f, y2 - 8.0f}, {x2 + 6.0f, y2 - 8.0f}, {x2, y2 - 1.0f}, lineColor);
    }

    for (int row = 0; row < count; ++row)
    {
        int specIndex = base + row;
        const TankSpec& spec = GetTankSpec(specIndex);
        Rectangle card = GetTankRowRect(row, screenWidth, screenHeight, scroll);
        bool hovered = CheckCollisionPointRec(mouse, card);
        bool selected = row == selectedRow;
        bool unlocked = IsTankUnlocked(specIndex, tankMask);

        Color fill = hovered || selected ? Color{42, 48, 32, 245} : Color{24, 28, 18, 235};
        DrawRectangleRounded(card, 0.08f, 8, fill);
        DrawRectangleRoundedLines(card, 0.08f, 8, selected ? GOLD : (hovered ? nationColor : Color{88, 92, 78, 255}));

        // Tier chevron on the left edge.
        DrawRectangle(static_cast<int>(card.x), static_cast<int>(card.y), 6, static_cast<int>(cardHeight),
                      unlocked ? nationColor : Color{70, 70, 64, 255});

        int x = static_cast<int>(card.x) + 20;
        int y = static_cast<int>(card.y) + 9;
        Color nameColor = unlocked ? RAYWHITE : Color{130, 130, 125, 255};
        DrawText(TextFormat("T%d  %s", spec.tier, spec.name), x, y, 22, nameColor);
        DrawText(TextFormat("%d", spec.year), x + 250, y + 4, 15, Color{180, 185, 170, 220});

        DrawText(TextFormat("F%.0f/S%.0f/R%.0f T%.0f/%.0f/%.0f", spec.armor.hullFront, spec.armor.hullSide, spec.armor.hullRear,
                            spec.armor.turretFront, spec.armor.turretSide, spec.armor.turretRear),
                 x, y + 30, 13, Color{170, 200, 170, 230});
        DrawText(TextFormat("%.0fpen %.0fdmg RRW%d", spec.gun.penetration, spec.gun.damage, spec.rrw),
                 x, y + 48, 13, Color{220, 180, 140, 230});
        DrawText(TextFormat("%.0fkm/h", spec.maxSpeed*3.6f), x + 250, y + 30, 13, Color{180, 190, 195, 220});

        if (!unlocked)
        {
            int cost = GetTankUnlockCost(spec);
            DrawText(TextFormat("%d TM", cost), static_cast<int>(card.x + card.width) - 98, y + 50, 15,
                     thunderMetal >= cost ? GOLD : Color{150, 120, 90, 255});
        }
        else if (selected)
        {
            DrawText("ENTER: DEPLOY", static_cast<int>(card.x + card.width) - 128, y + 50, 13, GOLD);
        }
    }

    EndScissorMode();

    float maxScroll = GetTankTreeMaxScroll(screenWidth, screenHeight);
    if (maxScroll > 1.0f)
    {
        Rectangle track = {static_cast<float>(screenWidth) - 22.0f, 104.0f, 5.0f, static_cast<float>(clipHeight)};
        DrawRectangleRec(track, {70, 74, 68, 170});
        float thumbHeight = std::max(28.0f, track.height*track.height/(track.height + maxScroll));
        float thumbY = track.y + (track.height - thumbHeight)*(scroll/maxScroll);
        DrawRectangleRec({track.x, thumbY, track.width, thumbHeight}, {190, 164, 108, 230});
    }

    // Big clickable deploy button — the obvious way into battle, no hotkey knowledge needed.
    int selSpecIndex = base + selectedRow;
    bool selUnlocked = IsTankUnlocked(selSpecIndex, tankMask);
    if (selUnlocked)
    {
        Rectangle deployBtn = {screenWidth*0.5f - 170.0f, static_cast<float>(screenHeight) - 78.0f, 340.0f, 52.0f};
        bool btnHover = CheckCollisionPointRec(mouse, deployBtn);
        DrawRectangleRec(deployBtn, btnHover ? Color{96, 130, 62, 255} : Color{70, 98, 46, 255});
        DrawRectangleLinesEx(deployBtn, 2.0f, {170, 200, 120, 255});
        const char* dt2 = "DEPLOY  [ENTER]";
        DrawText(dt2, static_cast<int>(deployBtn.x) + 170 - MeasureText(dt2, 22)/2, static_cast<int>(deployBtn.y) + 15, 22, Color{240, 245, 225, 255});
    }
    else
    {
        const char* lockText = "RESEARCH this machine first  [R]";
        DrawText(lockText, screenWidth/2 - MeasureText(lockText, 18)/2, screenHeight - 64, 18, Color{200, 160, 110, 255});
    }

    DrawText("UP/DOWN choose | ENTER deploy | R research | N enemy nation | M enemy strength | F free-for-all | ESC back", 24, screenHeight - 34, 15, Color{200, 205, 195, 200});

    // Opposition matchup panel, right edge.
    int px = screenWidth - 320;
    int py = 120;
    DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), 290.0f, 104.0f}, 0.08f, 8, Color{20, 24, 16, 230});
    DrawRectangleRoundedLines({static_cast<float>(px), static_cast<float>(py), 290.0f, 104.0f}, 0.08f, 8, Color{120, 110, 90, 200});
    DrawText(g_ffaMode ? "FREE-FOR-ALL" : "OPPOSITION", px + 16, py + 10, 17, g_ffaMode ? Color{255, 90, 70, 255} : GOLD);
    const char* enemyNationName = g_enemyNationPick < 0 ? "HISTORICAL (AUTO)" : GetNationName(static_cast<Nation>(g_enemyNationPick));
    const char* strengthName = g_enemyTierOffset == 0 ? "EQUAL TIER" : (g_enemyTierOffset == -1 ? "WEAKER (-1)" : "MUCH WEAKER (-2)");
    DrawText(TextFormat("nation:   %s", enemyNationName), px + 16, py + 36, 14, RAYWHITE);
    DrawText(TextFormat("strength: %s", strengthName), px + 16, py + 56, 14, RAYWHITE);
    DrawText("N nation  M strength  F FFA   M cycle strength", px + 16, py + 80, 12, Color{170, 175, 160, 200});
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
    // Deliberately non-monotone: consecutive connectors cross one another,
    // visually intertwining the aircraft line instead of a straight ladder.
    constexpr int lanes[] = {1, 0, 2, 1, 0, 2, 0, 1, 2, 1};
    return lanes[row%10];
}



Rectangle GetTechNodeRect(int specIndex, int screenWidth, int screenHeight, float scroll)
{
    int row = specIndex%kAircraftsPerNation;
    float treeWidth = GetTechTreeWidth(screenWidth);
    float marginX = std::max(20.0f, treeWidth*0.03f);
    float nodeWidth = std::min(300.0f, treeWidth*0.36f);
    float laneSpacing = (treeWidth - marginX*2.0f - nodeWidth)/2.0f;
    int lane = GetTechNodeLane(row);
    float top = GetTechTreeTop(screenHeight);
    float nodeHeight = GetTechNodeHeight(screenHeight);
    float step = GetTechNodeStep(screenHeight);

    return {
        marginX + lane*laneSpacing,
        top + row*step - scroll,
        nodeWidth,
        nodeHeight
    };
}



Rectangle GetLanTreeButtonRect(int screenWidth, int screenHeight)
{
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);
    return {sidebar.x + 18.0f, screenHeight - 62.0f, sidebar.width - 36.0f, 40.0f};
}



// Workshop rects are captured as the sidebar draws itself every frame: the
// content flows top-down with variable height, so the only positions that are
// guaranteed to match the pixels are the ones the draw pass itself used.
// Clicks therefore hit-test against last frame's capture — exact in practice,
// because the layout only moves when the selection changes.
static Rectangle s_fighterRects[5] = {};
static Rectangle s_ordnanceRects[2] = {};

void DrawTechTreeMenu(int screenWidth, int screenHeight, int selectedSpecIndex, int thunderMetal, unsigned long long unlockedMask, float treeScroll, Texture2D previewTexture, int menuNation)
{
    Vector2 mouse = GetMousePosition();
    Nation nation = static_cast<Nation>(menuNation);
    Color treeNationColor = GetNationInterfaceColor(nation);
    bool axisTree = menuNation == static_cast<int>(Nation::Axis);
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, Color{12, 22, 34, 255}, Color{25, 43, 49, 255});
    DrawRectangle(0, 0, screenWidth, 78, Color{5, 11, 18, 190});

    // Back-to-nations button.
    Rectangle backButton = GetTechBackButtonRect();
    bool backHovered = CheckCollisionPointRec(mouse, backButton);
    DrawRectangleRounded(backButton, 0.18f, 8, backHovered ? Color{52, 74, 82, 255} : Color{28, 42, 50, 255});
    DrawRectangleRoundedLines(backButton, 0.18f, 8, Color{120, 138, 142, 220});
    const char* backText = "<  NATIONS";
    DrawText(backText, static_cast<int>(backButton.x + backButton.width*0.5f - MeasureText(backText, 17)*0.5f),
             static_cast<int>(backButton.y) + 12, 17, RAYWHITE);

    const char* nationTitle = axisTree ? "AXIS / ALT-HISTORY" : GetNationName(nation);
    const char* title = TextFormat("%s  -  AIRCRAFT TECH TREE", nationTitle);
    DrawText(title, screenWidth/2 - MeasureText(title, 27)/2, 24, 27, treeNationColor);
    DrawText(TextFormat("THUNDER METAL: %d", thunderMetal), screenWidth - 265, 31, 18, GOLD);
    DrawText(TextFormat("RED DIAMONDS: %d", g_redDiamonds), screenWidth - 265, 54, 15, Color{230, 90, 100, 255});
    DrawText(axisTree
        ? "Real Axis aircraft through 1944, then fictional alternate-history designs blending captured foreign technology."
        : "Progression through real service aircraft, from interwar machines to the present day.",
             24, 84, 14, Color{205, 218, 220, 205});

    float treeTop = GetTechTreeTop(screenHeight);
    float viewportBottom = GetTechTreeViewportBottom(screenHeight);
    float viewportHeight = viewportBottom - treeTop;

    BeginScissorMode(0, static_cast<int>(treeTop) - 4, static_cast<int>(GetTechTreeWidth(screenWidth)), static_cast<int>(viewportHeight) + 8);

    int nationBase = menuNation*kAircraftsPerNation;

    // Faint skip-row links woven behind the main progression, so the lines
    // form an interlaced web rather than isolated diagonals.
    for (int row = 0; row < kAircraftsPerNation - 2; ++row)
    {
        Rectangle a = GetTechNodeRect(nationBase + row, screenWidth, screenHeight, treeScroll);
        Rectangle b = GetTechNodeRect(nationBase + row + 2, screenWidth, screenHeight, treeScroll);
        Vector2 from = {a.x + a.width*0.5f, a.y + a.height};
        Vector2 to = {b.x + b.width*0.5f, b.y};
        DrawLineEx(from, to, 1.5f, Color{110, 128, 132, 48});
    }

    // Main progression connectors weaving across the lanes.
    for (int row = 0; row < kAircraftsPerNation - 1; ++row)
    {
        Rectangle a = GetTechNodeRect(nationBase + row, screenWidth, screenHeight, treeScroll);
        Rectangle b = GetTechNodeRect(nationBase + row + 1, screenWidth, screenHeight, treeScroll);
        Vector2 from = {a.x + a.width*0.5f, a.y + a.height};
        Vector2 to = {b.x + b.width*0.5f, b.y};
        bool bothUnlocked = IsAircraftUnlocked(nationBase + row, unlockedMask) && IsAircraftUnlocked(nationBase + row + 1, unlockedMask);
        DrawLineEx(from, to, 3.5f, bothUnlocked ? Color{198, 170, 82, 170} : Color{140, 158, 160, 115});
    }

    // Aircraft nodes for this nation only.
    for (int row = 0; row < kAircraftsPerNation; ++row)
    {
        int index = nationBase + row;
        const AircraftSpec& spec = GetAircraftSpec(index);
        Rectangle rect = GetTechNodeRect(index, screenWidth, screenHeight, treeScroll);
        if (rect.y + rect.height < treeTop - 4.0f || rect.y > viewportBottom + 4.0f) continue;

        bool unlocked = IsAircraftUnlocked(index, unlockedMask);
        bool selected = index == selectedSpecIndex;
        bool hovered = CheckCollisionPointRec(mouse, rect);
        Color nationColor = GetNationInterfaceColor(spec.nation);

        Color fill = unlocked ? Color{28, 42, 48, 235} : Color{17, 23, 28, 235};
        if (hovered) fill = unlocked ? Color{39, 59, 65, 245} : Color{28, 33, 38, 245};
        DrawRectangleRounded(rect, 0.12f, 8, fill);

        Color border = selected ? GOLD : (unlocked ? nationColor : Color{88, 93, 96, 255});
        DrawRectangleRoundedLines(rect, 0.12f, 8, border);
        if (selected) DrawRectangleRoundedLines({rect.x - 2.0f, rect.y - 2.0f, rect.width + 4.0f, rect.height + 4.0f}, 0.12f, 8, GOLD);

        int x = static_cast<int>(rect.x) + 12;
        int y = static_cast<int>(rect.y) + 8;
        Color nameColor = unlocked ? RAYWHITE : Color{125, 130, 132, 255};
        DrawText(spec.name, x, y, 17, nameColor);
        DrawText(spec.role, x, y + 24, 12, Color{160, 172, 174, 210});

        DrawText(TextFormat("TIER %d", spec.tier), x, static_cast<int>(rect.y + rect.height) - 26, 11,
                 unlocked ? nationColor : Color{110, 116, 118, 255});

        const char* yearText = spec.fictional ? TextFormat("%d ALT", spec.year) : TextFormat("%d", spec.year);
        DrawText(yearText, static_cast<int>(rect.x + rect.width) - (spec.fictional ? 72 : 50), y, 12,
                 spec.fictional ? Color{230, 129, 59, 255} : nationColor);

        if (unlocked)
        {
            DrawText("READY", static_cast<int>(rect.x + rect.width) - 55, static_cast<int>(rect.y + rect.height) - 24, 11, Color{95, 215, 120, 255});
        }
        else if (AircraftVariantOwner(index) >= 0)
        {
            DrawText("FAMILY", static_cast<int>(rect.x + rect.width) - 58, static_cast<int>(rect.y + rect.height) - 24, 11, Color{150, 170, 200, 255});
        }
        else
        {
            DrawText(TextFormat("%d TM", GetAircraftUnlockCost(spec)), static_cast<int>(rect.x + rect.width) - 62, static_cast<int>(rect.y + rect.height) - 24, 11, Color{198, 170, 82, 255});
        }

        int barWidth = static_cast<int>(rect.width) - 168;
        DrawMenuStatBar("SPD", spec.speedFactor, x + 58, static_cast<int>(rect.y + rect.height) - 28, std::max(40, barWidth), 0.75f, 2.45f);
    }

    // ---- The custom line: five rows below the tree proper. A dotted descent
    // line links the tree's last row to the row, marking it as a side path
    // rather than progression. ----
    {
        Rectangle lastNode = GetTechNodeRect(nationBase + kAircraftsPerNation - 1, screenWidth, screenHeight, treeScroll);
        Rectangle firstCustom = GetCustomNodeRect(0, screenWidth, screenHeight, treeScroll);
        float linkX = lastNode.x + lastNode.width*0.5f;
        float linkX2 = firstCustom.x + firstCustom.width*0.5f;
        for (float yy = lastNode.y + lastNode.height; yy < firstCustom.y; yy += 10.0f)
            DrawCircle(static_cast<int>(linkX + (linkX2 - linkX)*((yy - lastNode.y)/(firstCustom.y - lastNode.y + 1.0f))), static_cast<int>(yy), 1.6f, Color{200, 80, 90, 130});
    }

    for (int ci = 0; ci < kCustomSpecCount; ++ci)
    {
        int index = kCustomSpecBase + ci;
        const AircraftSpec& spec = GetAircraftSpec(index);
        Rectangle rect = GetCustomNodeRect(ci, screenWidth, screenHeight, treeScroll);
        if (rect.y + rect.height < treeTop - 4.0f || rect.y > viewportBottom + 4.0f) continue;

        bool unlocked = IsAircraftUnlocked(index, unlockedMask);
        bool selected = index == selectedSpecIndex;
        bool hovered = CheckCollisionPointRec(mouse, rect);
        Color fill = unlocked ? Color{44, 24, 26, 235} : Color{20, 14, 16, 235};
        if (hovered) fill = unlocked ? Color{62, 34, 36, 245} : Color{32, 22, 24, 245};
        DrawRectangleRounded(rect, 0.12f, 8, fill);
        Color border = selected ? GOLD : Color{200, 80, 90, 220};
        DrawRectangleRoundedLines(rect, 0.12f, 8, border);
        if (selected) DrawRectangleRoundedLines({rect.x - 2.0f, rect.y - 2.0f, rect.width + 4.0f, rect.height + 4.0f}, 0.12f, 8, GOLD);

        int x = static_cast<int>(rect.x) + 8;
        int y = static_cast<int>(rect.y) + 6;
        DrawText(spec.name, x, y, 12, unlocked ? RAYWHITE : Color{150, 130, 132, 255});
        const AircraftSpec& base = GetAircraftSpec(kCustomVehicleBase[ci]);
        DrawText(TextFormat("custom %s", base.name), x, y + 18, 9, Color{160, 140, 142, 200});
        if (unlocked)
            DrawText("READY", x, static_cast<int>(rect.y + rect.height) - 16, 10, Color{95, 215, 120, 255});
        else
            DrawText(TextFormat("%d RD", kCustomVehicleCost[ci]), x, static_cast<int>(rect.y + rect.height) - 16, 10, Color{230, 90, 100, 255});
    }

    EndScissorMode();

    // Scrollbar for the much longer 1940s-1980s tree.
    float maxScroll = GetTechTreeMaxScroll(screenWidth, screenHeight);
    if (maxScroll > 1.0f)
    {
        float trackX = GetTechTreeWidth(screenWidth) - 9.0f;
        DrawRectangle(static_cast<int>(trackX), static_cast<int>(treeTop), 5, static_cast<int>(viewportHeight), Color{255, 255, 255, 24});
        float thumbHeight = std::max(34.0f, viewportHeight*viewportHeight/(viewportHeight + maxScroll));
        float thumbY = treeTop + (viewportHeight - thumbHeight)*(treeScroll/maxScroll);
        DrawRectangle(static_cast<int>(trackX), static_cast<int>(thumbY), 5, static_cast<int>(thumbHeight), Color{198, 170, 82, 210});
    }

    // Selected aircraft sidebar: rotating hangar preview, statistics, and a
    // proper armament breakdown instead of the old cramped bottom strip.
    const AircraftSpec& selected = GetAircraftSpec(selectedSpecIndex);
    bool selectedUnlocked = IsAircraftUnlocked(selectedSpecIndex, unlockedMask);
    const ArmamentSpec& armament = selected.armament;
    Color nationColor = GetNationInterfaceColor(selected.nation);
    Rectangle sidebar = GetTechSidebarRect(screenWidth, screenHeight);

    DrawRectangleRounded(sidebar, 0.045f, 8, Color{9, 16, 23, 235});
    DrawRectangleRoundedLines(sidebar, 0.045f, 8, nationColor);
    DrawRectangle(static_cast<int>(sidebar.x) + 1, static_cast<int>(sidebar.y) + 1, 5, static_cast<int>(sidebar.height) - 2,
                  selectedUnlocked ? nationColor : Color{88, 93, 96, 255});

    int sideX = static_cast<int>(sidebar.x) + 22;
    int sideY = static_cast<int>(sidebar.y) + 16;
    int sideWidth = static_cast<int>(sidebar.width) - 38;

    DrawText(selected.name, sideX, sideY, 26, selectedUnlocked ? RAYWHITE : Color{145, 150, 152, 255});
    const char* authenticity = selected.fictional ? "FICTIONAL ALT-HISTORY" : "HISTORICAL";
    DrawText(TextFormat("%s  |  %d  |  %s", GetNationName(selected.nation), selected.year, authenticity),
             sideX, sideY + 34, 14, selected.fictional ? Color{230, 129, 59, 255} : nationColor);
    DrawText(TextFormat("%s  |  %s", selected.role, selected.propulsion == PropulsionType::Jet ? "JET" : "PISTON"),
             sideX, sideY + 56, 13, Color{190, 198, 200, 215});

    // Hangar preview viewport: the rotating aircraft is rendered offscreen in
    // the menu loop because BeginMode3D always resets the viewport to the full
    // window, which would escape any scissored sub-rectangle.
    float previewHeight = std::min(sidebar.height*0.25f, 210.0f);
    Rectangle previewRect = {sidebar.x + 14.0f, sidebar.y + 92.0f, sidebar.width - 28.0f, previewHeight};
    Rectangle previewSource = {0.0f, 0.0f, static_cast<float>(previewTexture.width), -static_cast<float>(previewTexture.height)};
    DrawTexturePro(previewTexture, previewSource, previewRect, {0.0f, 0.0f}, 0.0f, WHITE);
    DrawRectangleLines(static_cast<int>(previewRect.x), static_cast<int>(previewRect.y),
                       static_cast<int>(previewRect.width), static_cast<int>(previewRect.height), Color{120, 138, 142, 170});
    DrawText("HANGAR PREVIEW", static_cast<int>(previewRect.x) + 8, static_cast<int>(previewRect.y) + 6, 11, Color{225, 232, 234, 200});

    // Performance statistics.
    int statsY = static_cast<int>(previewRect.y + previewRect.height) + 16;
    DrawText("PERFORMANCE", sideX, statsY, 13, GOLD);
    DrawMenuStatBar("SPEED", selected.speedFactor, sideX, statsY + 22, sideWidth, 0.75f, 2.45f);
    DrawMenuStatBar("AGILITY", selected.agilityFactor, sideX, statsY + 46, sideWidth, 0.78f, 1.25f);
    DrawMenuStatBar("ARMOR", selected.toughnessFactor, sideX, statsY + 70, sideWidth, 0.72f, 1.35f);
    DrawMenuStatBar("FIREPOWER", selected.firepowerFactor, sideX, statsY + 94, sideWidth, 0.6f, 1.9f);

    // Armament breakdown with gun and missile counts drawn as small icons.
    int weaponsY = statsY + 128;
    DrawText("ARMAMENT", sideX, weaponsY, 13, GOLD);
    DrawText(armament.description, sideX, weaponsY + 22, 13, Color{220, 205, 155, 240});

    int lineY = weaponsY + 48;
    if (armament.machineGunCount > 0)
    {
        for (int i = 0; i < std::min(armament.machineGunCount, 10); ++i)
        {
            DrawRectangle(sideX + 8 + i*7, lineY + 3, 3, 9, Color{235, 205, 120, 255});
        }
        DrawText(TextFormat("MACHINE GUNS   %dx   %.0f rpm   %.0f m/s", armament.machineGunCount,
                            armament.machineGunRpm, armament.machineGunSpeed),
                 sideX + 86, lineY, 12, Color{200, 208, 210, 225});
        lineY += 20;
    }
    if (armament.cannonCount > 0)
    {
        for (int i = 0; i < std::min(armament.cannonCount, 10); ++i)
        {
            DrawRectangle(sideX + 8 + i*10, lineY + 2, 5, 11, Color{235, 150, 82, 255});
        }
        DrawText(TextFormat("CANNON   %dx   %.0f rpm   %.0f m/s", armament.cannonCount,
                            armament.cannonRpm, armament.cannonSpeed),
                 sideX + 86, lineY, 12, Color{200, 208, 210, 225});
        lineY += 20;
    }
    if (armament.missileCount > 0)
    {
        for (int i = 0; i < std::min(armament.missileCount, 8); ++i)
        {
            int iconX = sideX + 8 + i*11;
            DrawRectangle(iconX, lineY + 3, 4, 10, Color{144, 205, 235, 255});
            DrawTriangle({static_cast<float>(iconX), static_cast<float>(lineY + 3)},
                         {static_cast<float>(iconX + 4), static_cast<float>(lineY + 3)},
                         {static_cast<float>(iconX + 2), static_cast<float>(lineY - 1)}, Color{144, 205, 235, 255});
        }
        DrawText(TextFormat("MISSILES   %dx   range %.1f km   %.0f m/s", armament.missileCount,
                            armament.missileRange/1000.0f, armament.missileSpeed),
                 sideX + 100, lineY, 12, Color{144, 205, 235, 235});
        lineY += 20;
    }
    if (armament.machineGunCount == 0 && armament.cannonCount == 0)
    {
        DrawText("No fixed guns - external gun pod only", sideX, lineY, 12, Color{200, 208, 210, 200});
        lineY += 20;
    }

    // ---- Fighter Upgrades workshop (fighter_upgrades column) ----
    if (selectedUnlocked)
    {
        static const char* fighterNames[5] = {"ENGINE", "AIRFRAME", "WEAPONS", "TACTICS", "SHIELD"};
        Vector2 mpos = GetMousePosition();
        // 2x2 grid flowing directly under the armament list: the sidebar has
        // no room for four full-width rows, and caching the cells as they are
        // drawn keeps the click handling in exact agreement with the pixels.
        int upgradeY = lineY + 8;
        DrawText("FIGHTER UPGRADES", sideX, upgradeY, 13, GOLD);
        DrawText("engine spd  airframe turn+hp  weapons fire  tactics flares  shield +10%/lvl", sideX + 128, upgradeY + 2, 9, Color{130, 128, 116, 255});
        upgradeY += 20;
        float cellWidth = (sideWidth - 8.0f)*0.5f;
        for (int line = 0; line < 5; ++line)
        {
            int gridX = line%2;
            int gridY = line/2;
            Rectangle cell = {static_cast<float>(sideX) + gridX*(cellWidth + 8.0f),
                              static_cast<float>(upgradeY) + gridY*30.0f, cellWidth, 26.0f};
            if (line == 4) cell.width = cellWidth*2.0f + 8.0f;  // shield row spans the full width: it is the headline upgrade
            s_fighterRects[line] = cell;
            int rx = static_cast<int>(cell.x);
            int ry = static_cast<int>(cell.y);
            int rw = static_cast<int>(cell.width);
            int fLevel = g_fighterUpgrades[AircraftUnlockBit(selectedSpecIndex)][line];
            int fCost = GetFighterUpgradeCost(selectedSpecIndex, line);
            bool fMaxed = fLevel >= 3;
            bool fAffordable = !fMaxed && thunderMetal >= fCost;
            bool fHover = CheckCollisionPointRec(mpos, cell);
            DrawRectangle(rx, ry, rw, 26, fHover && fAffordable ? Color{52, 58, 38, 255} : Color{30, 34, 26, 255});
            DrawRectangleLines(rx, ry, rw, 26, fAffordable ? Color{150, 170, 100, 255} : Color{80, 84, 70, 255});
            DrawText(fighterNames[line], rx + 7, ry + 3, 11, fAffordable ? Color{230, 230, 205, 255} : Color{150, 150, 140, 255});
            for (int p = 0; p < 3; ++p)
                DrawRectangle(rx + 7 + p*12, ry + 16, 9, 6, p < fLevel ? Color{255, 200, 90, 255} : Color{64, 64, 58, 255});
            const char* fCostText = fMaxed ? "MAX" : TextFormat("%d", fCost);
            DrawText(fCostText, rx + rw - MeasureText(fCostText, 12) - 7, ry + 7, 12,
                     fMaxed ? Color{255, 200, 90, 255} : (fAffordable ? GOLD : Color{150, 110, 80, 255}));
        }
        lineY = upgradeY + 92;
    }

    // ---- Ordnance shop (account-wide stockpile, cloud-persisted) ----
    // Flows directly under the workshop content, cells cached for the clicks.
    {
        Vector2 mpos = GetMousePosition();
        DrawText("ORDNANCE", sideX, lineY + 4, 13, GOLD);
        float cellWidth = (sideWidth - 8.0f)*0.5f;
        for (int line = 0; line < 2; ++line)
        {
            Rectangle cell = {static_cast<float>(sideX) + line*(cellWidth + 8.0f),
                              static_cast<float>(lineY) + 24.0f, cellWidth, 26.0f};
            s_ordnanceRects[line] = cell;
            int rx = static_cast<int>(cell.x);
            int ry = static_cast<int>(cell.y);
            int rw = static_cast<int>(cell.width);
            bool bombs = line == 0;
            int stock = bombs ? g_ordnanceBombs : g_ordnanceRockets;
            int packSize = bombs ? kBombPackSize : kRocketPackSize;
            int cost = bombs ? kBombPackCost : kRocketPackCost;
            bool affordable = thunderMetal >= cost;
            bool hover = CheckCollisionPointRec(mpos, cell);
            DrawRectangle(rx, ry, rw, 26, hover && affordable ? Color{58, 48, 30, 255} : Color{34, 30, 24, 255});
            DrawRectangleLines(rx, ry, rw, 26, affordable ? Color{190, 150, 90, 255} : Color{86, 78, 66, 255});
            const char* ordnanceName = bombs ? "BOMB x" : "RKT x";
            DrawText(TextFormat("%s%d", ordnanceName, stock), rx + 7, ry + 3, 11,
                     stock > 0 ? Color{255, 200, 110, 255} : Color{150, 142, 128, 255});
            const char* costText = TextFormat("+%d/%dTM", packSize, cost);
            DrawText(costText, rx + 7, ry + 15, 10, affordable ? GOLD : Color{150, 110, 80, 255});
        }
    }

    // Status line just above the start button.
    Rectangle startButton = GetStartButtonRect(screenWidth, screenHeight);
    int variantOwner = AircraftVariantOwner(selectedSpecIndex);
    if (!selectedUnlocked && variantOwner >= 0)
    {
        // Family variants are never purchased directly: they unlock together
        // with their primary. Point the player at the primary instead.
        const char* ownerName = GetAircraftSpec(variantOwner).name;
        DrawText(TextFormat("VARIANT - INCLUDED WITH %s", ownerName),
                 sideX, static_cast<int>(startButton.y) - 74, 14, Color{150, 170, 200, 255});
    }
    else if (!selectedUnlocked && IsCustomVehicle(selectedSpecIndex))
    {
        int rdCost = kCustomVehicleCost[selectedSpecIndex - kCustomSpecBase];
        bool affordable = g_redDiamonds >= rdCost;
        DrawText(TextFormat("CUSTOM PRICE: %d RED DIAMONDS", rdCost),
                 sideX, static_cast<int>(startButton.y) - 74, 14, affordable ? Color{230, 90, 100, 255} : Color{220, 105, 76, 255});
        Rectangle researchButton = GetResearchButtonRect(screenWidth, screenHeight);
        bool researchHovered = CheckCollisionPointRec(mouse, researchButton);
        Color researchFill = affordable ? (researchHovered ? Color{150, 52, 60, 255} : Color{112, 36, 42, 255}) : Color{58, 62, 64, 255};
        DrawRectangleRounded(researchButton, 0.16f, 8, researchFill);
        DrawRectangleRoundedLines(researchButton, 0.16f, 8, affordable ? Color{230, 90, 100, 255} : Color{100, 104, 105, 255});
        const char* researchText = affordable ? "BUY CUSTOM" : "NOT ENOUGH RD";
        DrawText(researchText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(researchText, 16)*0.5f),
                 static_cast<int>(researchButton.y) + 8, 16, affordable ? RAYWHITE : Color{145, 148, 150, 255});
    }
    else if (!selectedUnlocked)
    {
        int cost = GetAircraftUnlockCost(selected);
        bool affordable = thunderMetal >= cost;
        DrawText(TextFormat("RESEARCH COST: %d TM", cost),
                 sideX, static_cast<int>(startButton.y) - 74, 14, affordable ? GOLD : Color{220, 105, 76, 255});
        Rectangle researchButton = GetResearchButtonRect(screenWidth, screenHeight);
        bool researchHovered = CheckCollisionPointRec(mouse, researchButton);
        Color researchFill = affordable ? (researchHovered ? Color{150, 122, 48, 255} : Color{112, 90, 34, 255}) : Color{58, 62, 64, 255};
        DrawRectangleRounded(researchButton, 0.16f, 8, researchFill);
        DrawRectangleRoundedLines(researchButton, 0.16f, 8, affordable ? GOLD : Color{100, 104, 105, 255});
        const char* researchText = affordable ? "RESEARCH" : "NOT ENOUGH TM";
        DrawText(researchText, static_cast<int>(researchButton.x + researchButton.width*0.5f - MeasureText(researchText, 16)*0.5f),
                 static_cast<int>(researchButton.y) + 8, 16, affordable ? RAYWHITE : Color{145, 148, 150, 255});
    }

    bool startHovered = CheckCollisionPointRec(mouse, startButton);
    Color buttonColor = selectedUnlocked ? (startHovered ? Color{74, 139, 83, 255} : Color{48, 103, 62, 255}) : Color{58, 62, 64, 255};
    DrawRectangleRounded(startButton, 0.16f, 8, buttonColor);
    DrawRectangleRoundedLines(startButton, 0.16f, 8, selectedUnlocked ? Color{125, 224, 133, 255} : Color{100, 104, 105, 255});
    const char* startText = selectedUnlocked ? "START SORTIE" : "AIRCRAFT LOCKED";
    DrawText(startText, static_cast<int>(startButton.x + startButton.width*0.5f - MeasureText(startText, 20)*0.5f),
             static_cast<int>(startButton.y) + 13, 20, selectedUnlocked ? RAYWHITE : Color{145, 148, 150, 255});

    if (selectedUnlocked)
    {
        Rectangle lanButton = GetLanTreeButtonRect(screenWidth, screenHeight);
        bool lanHovered = CheckCollisionPointRec(mouse, lanButton);
        DrawRectangleRounded(lanButton, 0.16f, 8, lanHovered ? Color{58, 96, 128, 255} : Color{34, 62, 90, 255});
        DrawRectangleRoundedLines(lanButton, 0.16f, 8, Color{110, 170, 225, 255});
        const char* lanText = "LAN LOBBY";
        DrawText(lanText, static_cast<int>(lanButton.x + lanButton.width*0.5f - MeasureText(lanText, 16)*0.5f),
                 static_cast<int>(lanButton.y) + 9, 16, RAYWHITE);
    }

    // Browsing hints in the tree footer area.
    DrawText("Arrows / mouse: browse   |   R or RESEARCH button: unlock   |   Enter: start sortie   |   Esc: back to nations",
             24, screenHeight - 22, 12, Color{150, 160, 162, 200});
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
    if (line < 0 || line > 3) return {};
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
