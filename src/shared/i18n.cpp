#include "i18n.h"
#include "gamedata.h"
#include <cstring>
#include <unordered_map>
#include <string>
#include <vector>

namespace
{

int g_language = WC_LANG_ENGLISH;

// ---------------------------------------------------------------------------
// Font pipeline: DejaVu Sans covers ASCII, Latin-1, Latin Extended-A (Spanish
// accents) and the Cyrillic block (Russian). Loaded once at a 32-pixel base —
// large enough that menu text stays crisp, small enough the atlas stays lean.
// ---------------------------------------------------------------------------
Font g_uiFont = {};
bool g_fontTried = false;

Font LoadUiFontInternal()
{
    std::string path = AppRelativePath("assets/fonts/DejaVuSans.ttf");
    if (!FileExists(path.c_str())) return {};

    // Glyph set: printable ASCII, Latin-1 supplement, Latin Extended-A,
    // Cyrillic + supplement, and the punctuation the UI actually uses.
    std::vector<int> codepoints;
    for (int c = 32; c <= 126; ++c) codepoints.push_back(c);
    for (int c = 160; c <= 255; ++c) codepoints.push_back(c);
    for (int c = 0x0100; c <= 0x017F; ++c) codepoints.push_back(c);
    for (int c = 0x0400; c <= 0x04FF; ++c) codepoints.push_back(c);
    int extras[] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x2022, 0x00AB, 0x00BB, 0x2192};
    for (int c : extras) codepoints.push_back(c);

    Font font = LoadFontEx(path.c_str(), 32, codepoints.data(), static_cast<int>(codepoints.size()));
    if (font.texture.id == 0) return {};
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}

} // namespace

Font WcUiFont()
{
    if (!g_fontTried)
    {
        g_fontTried = true;
        g_uiFont = LoadUiFontInternal();
    }
    return g_uiFont;
}

void WcUnloadUiFont()
{
    if (g_uiFont.texture.id != 0) UnloadFont(g_uiFont);
    g_uiFont = {};
    g_fontTried = false;
}

void WcSetLanguage(int language)
{
    g_language = (language >= 0 && language < WC_LANG_COUNT) ? language : WC_LANG_ENGLISH;
}

int WcGetLanguage()
{
    return g_language;
}

const char* WcLanguageName(int language)
{
    switch (language)
    {
        case WC_LANG_RUSSIAN: return "Русский";
        case WC_LANG_SPANISH: return "Español";
        default: return "English";
    }
}

// ---------------------------------------------------------------------------
// The translation dictionary. Keys are the exact English strings the game
// draws; entries give [ru, es]. Anything missing falls back to English, so
// coverage can grow incrementally without ever breaking the UI.
// ---------------------------------------------------------------------------
namespace
{

struct Translation { const char* ru; const char* es; };
using Dictionary = std::unordered_map<std::string, Translation>;

const Dictionary& GetDictionary()
{
    static const Dictionary dict = {
        // ---- Login screen ----
        {"CALLSIGN", {"ПОЗЫВНОЙ", "INDICATIVO"}},
        {"PASSWORD", {"ПАРОЛЬ", "CONTRASEÑA"}},
        {"LOG IN", {"ВОЙТИ", "INICIAR SESIÓN"}},
        {"REGISTER", {"РЕГИСТРАЦИЯ", "REGISTRARSE"}},
        {"Tab: switch fields   |   Enter: log in   |   Esc: quit",
         {"Tab: смена поля   |   Enter: вход   |   Esc: выход",
          "Tab: cambiar campo   |   Enter: entrar   |   Esc: salir"}},

        // ---- Main menu / HQ ----
        {"AIR FORCES", {"ВВС", "FUERZAS AÉREAS"}},
        {"TANKS", {"ТАНКИ", "TANQUES"}},
        {"TANK DIVISION", {"ТАНКОВАЯ ДИВИЗИЯ", "DIVISIÓN ACORAZADA"}},
        {"MULTIPLAYER BATTLEGROUP", {"СЕТЕВАЯ БОЕВАЯ ГРУППА", "GRUPO DE BATALLA MULTIJUGADOR"}},
        {"HOST GAME", {"СОЗДАТЬ ИГРУ", "CREAR PARTIDA"}},
        {"JOIN GAME", {"ПРИСОЕДИНИТЬСЯ", "UNIRSE A PARTIDA"}},
        {"CONNECT", {"ПОДКЛЮЧИТЬСЯ", "CONECTAR"}},
        {"connect to a host", {"подключиться к хосту", "conectarse a un anfitrión"}},
        {"others join you", {"другие присоединяются к вам", "otros se unen a ti"}},
        {"HANGAR PREVIEW", {"АНГАР", "VISTA DEL HANGAR"}},
        {"PERFORMANCE", {"ХАРАКТЕРИСТИКИ", "RENDIMIENTO"}},
        {"ARMAMENT", {"ВООРУЖЕНИЕ", "ARMAMENTO"}},
        {"ORDNANCE", {"БОЕПРИПАСЫ", "MUNICIÓN"}},
        {"READY", {"ГОТОВ", "LISTO"}},
        {"FIRE", {"ОГОНЬ", "FUEGO"}},
        {"ENTER: DEPLOY", {"ENTER: В БОЙ", "ENTER: DESPLEGAR"}},
        {"YOU", {"ВЫ", "TÚ"}},
        {"YOUR MACHINE", {"ВАША МАШИНА", "TU MÁQUINA"}},
        {"Esc: back to tech tree", {"Esc: назад к дереву техники", "Esc: volver al árbol tecnológico"}},
        {"UP/DOWN choose | ENTER deploy | R research | N enemy nation | M enemy strength | F free-for-all | ESC back",
         {"UP/DOWN выбор | ENTER в бой | R исследование | N нация врага | M сила врага | F каждый сам | ESC назад",
          "UP/DOWN elegir | ENTER desplegar | R investigar | N nación enemiga | M fuerza enemiga | F todos contra todos | ESC atrás"}},
        {"Left/Right: choose division   |   Enter/click: open tree   |   Esc: quit",
         {"Left/Right: выбор дивизии   |   Enter/click: открыть дерево   |   Esc: выход",
          "Left/Right: elegir división   |   Enter/click: abrir árbol   |   Esc: salir"}},
        {"FREE-FOR-ALL", {"КАЖДЫЙ САМ ЗА СЕБЯ", "TODOS CONTRA TODOS"}},
        {"OPPOSITION", {"ПРОТИВНИК", "OPOSICIÓN"}},
        {"ALL VEHICLES UNLOCKED", {"ВСЕ МАШИНЫ ОТКРЫТЫ", "TODOS LOS VEHÍCULOS DESBLOQUEADOS"}},
        {"No fixed guns - external gun pod only",
         {"Нет встроенных пушек - только подвесной контейнер",
          "Sin cañones fijos - solo contenedor externo"}},
        {"Return to HQ to choose or unlock another aircraft.",
         {"Вернитесь в штаб, чтобы выбрать или открыть другой самолёт.",
          "Vuelve al cuartel para elegir o desbloquear otro avión."}},
        {"Return to HQ to choose or unlock another vehicle.",
         {"Вернитесь в штаб, чтобы выбрать или открыть другую машину.",
          "Vuelve al cuartel para elegir o desbloquear otro vehículo."}},
        {"DEPLOYMENT BRIEFING", {"ИНСТРУКТАЖ ПЕРЕД ВЫЛЕТОМ", "INFORME DE DESPLIEGUE"}},
        {"OPERATION", {"ОПЕРАЦИЯ", "OPERACIÓN"}},
        {"THE GROUND", {"МЕСТНОСТЬ", "EL TERRENO"}},
        {"A farming village at the crossroads, a second hamlet north.",
         {"Деревня на перекрёстке, вторая — к северу.",
          "Una aldea en el cruce de caminos, otra al norte."}},
        {"Weak points: lower glacis, gun mantlet, flanks.",
         {"Слабые места: нижний лист, маска орудия, борта.",
          "Puntos débiles: glacis inferior, mantelete, flancos."}},
        {"Bocage country, Normandy - dawn, light haze",
         {"Нормандия, бокаж — рассвет, лёгкая дымка",
          "Bocage de Normandía - amanecer, ligera neblina"}},
        {"8 machines in the first assault, reinforced in waves",
         {"8 машин в первой волне, подкрепления волнами",
          "8 máquinas en el primer asalto, reforzado en oleadas"}},
        {"No teams. No allies. Twelve machines of every nation",
         {"Без команд. Без союзников. Двенадцать машин всех наций",
          "Sin equipos. Sin aliados. Doce máquinas de todas las naciones"}},
        {"and every tier, and every one of them hunting you.",
         {"и всех уровней — и каждая охотится на вас.",
          "y de todos los niveles, y todas te cazan a ti."}},
        {"whenever their numbers thin. 5 allied wingmen on your line.",
         {"когда их ряды редеют. 5 ведомых на вашей линии.",
          "cuando mengüen sus filas. 5 aliados en tu línea."}},
        {"Hedgehog lines guard the northern approach. Burnt-out wrecks",
         {"Ежи прикрывают северный подход. Сгоревшие остовы",
          "Erizos defienden el acceso norte. Los restos quemados"}},
        {"from the last offensive are hard cover. Woodland on both flanks",
         {"прошлого наступления — надёжное укрытие. Лес на флангах",
          "de la última ofensiva son cobertura dura. Bosque en los flancos"}},
        {"conceals flanking moves. Houses stop shells; groves only hide you.",
         {"скрывает обходы. Дома держат снаряды; рощи лишь прячут вас.",
          "oculta los flanqueos. Las casas paran obuses; las arboledas solo te esconden."}},

        // ---- Combat / HUD ----
        {"AIRCRAFT CRITICAL - LOSS OF CONTROL", {"КРИТИЧЕСКИЕ ПОВРЕЖДЕНИЯ - ПОТЕРЯ УПРАВЛЕНИЯ", "AVIÓN CRÍTICO - PÉRDIDA DE CONTROL"}},
        {"AIRCRAFT DESTROYED", {"САМОЛЁТ УНИЧТОЖЕН", "AVIÓN DESTRUIDO"}},
        {"GUN DAMAGED", {"ОРУДИЕ ПОВРЕЖДЕНО", "CAÑÓN DAÑADO"}},
        {"GUN KNOCKED OUT", {"ОРУДИЕ ВЫВЕДЕНО ИЗ СТРОЯ", "CAÑÓN FUERA DE COMBATE"}},
        {"TRACK DAMAGED", {"ГУСЕНИЦА ПОВРЕЖДЕНА", "ORUGA DAÑADA"}},
        {"FLAMEOUT", {"ОТКАЗ ДВИГАТЕЛЯ", "PÉRDIDA DE MOTOR"}},
        {"TANK DESTROYED", {"ТАНК УНИЧТОЖЕН", "TANQUE DESTRUIDO"}},
        {"BATTLE DEBRIEF", {"ИТОГИ БОЯ", "INFORME DE BATALLA"}},
        {"SORTIE DEBRIEF", {"ИТОГИ ВЫЛЕТА", "INFORME DE SALIDA"}},
        {"PRESS ENTER OR CLICK TO CONTINUE", {"НАЖМИТЕ ENTER ИЛИ КЛИКНИТЕ ДЛЯ ПРОДОЛЖЕНИЯ", "PULSA ENTER O HAZ CLIC PARA CONTINUAR"}},
        {"TANK BASICS", {"ОСНОВЫ ТАНКОВ", "FUNDAMENTOS DE TANQUES"}},
        {"TANK BASICS COMPLETE", {"ОСНОВЫ ТАНКОВ ПРОЙДЕНЫ", "FUNDAMENTOS DE TANQUES COMPLETADOS"}},
        {"TRAINING COMPLETE", {"ОБУЧЕНИЕ ЗАВЕРШЕНО", "ENTRENAMIENTO COMPLETADO"}},
        {"FLIGHT & STRIKE BASICS", {"ОСНОВЫ ПОЛЁТА И УДАРА", "FUNDAMENTOS DE VUELO Y ATAQUE"}},
        {"W/S drive  A/D steer  mouse turret  LMB cannon  SPACE mg",
         {"W/S ход  A/D поворот  мышь башня  ЛКМ пушка  ПРОБЕЛ пулемёт",
          "W/S conducir  A/D girar  ratón torreta  LMB cañón  ESPACIO ametralladora"}},
        {"1/2/3 shells  V gunner sight", {"1/2/3 снаряды  V прицел", "1/2/3 proyectiles  V mira"}},
        {"[F] toggle mode", {"[F] смена режима", "[F] cambiar modo"}},
        {"W throttle up to taxi - pull back at speed to rotate",
         {"W газ для руления - потяните на скорости для взлёта",
          "W acelerar para rodar - tira a velocidad para rotar"}},
        {"Hold the mouse away from centre to turn, bring it back to centre to straighten out",
         {"Отводите мышь от центра для поворота, верните в центр для выравнивания",
          "Aleja el ratón del centro para girar, devuélvelo al centro para enderezar"}},
        {"HULL", {"КОРПУС", "CASCO"}},
        {"GUN", {"ОРУДИЕ", "CAÑÓN"}},

        // ---- Tech tree / sortie flow ----
        {"<  NATIONS", {"<  НАЦИИ", "<  NACIONES"}},
        {"START SORTIE", {"НАЧАТЬ ВЫЛЕТ", "INICIAR SALIDA"}},
        {"AIRCRAFT LOCKED", {"САМОЛЁТ ЗАКРЫТ", "AVIÓN BLOQUEADO"}},
        {"LAN LOBBY", {"СЕТЕВОЕ ЛОББИ", "SALA LAN"}},
        {"NATION", {"НАЦИЯ", "NACIÓN"}},
        {"RESEARCH", {"ИССЛЕДОВАТЬ", "INVESTIGAR"}},
        {"SPEED", {"СКОРОСТЬ", "VELOCIDAD"}},
        {"AGILITY", {"МАНЕВРЕННОСТЬ", "AGILIDAD"}},
        {"ARMOR", {"БРОНЯ", "BLINDAJE"}},
        {"FIREPOWER", {"ОГНЕВАЯ МОЩЬ", "POTENCIA DE FUEGO"}},
        {"ENGINE", {"ДВИГАТЕЛЬ", "MOTOR"}},
        {"AIRFRAME", {"ПЛАНЕР", "CÉLULA"}},
        {"WEAPONS", {"ВООРУЖЕНИЕ", "ARMAS"}},
        {"TACTICS", {"ТАКТИКА", "TÁCTICA"}},
        {"engine spd  airframe turn+hp  weapons fire  tactics flares+shield",
         {"скорость  поворот+прочность  огонь  тактика ИК-ловушки+щит",
          "velocidad  giro+hp  fuego  táctica bengalas+escudo"}},
        {"FIGHTER UPGRADES", {"УЛУЧШЕНИЯ", "MEJORAS"}},
        {"START ENGINE", {"ЗАПУСК ДВИГАТЕЛЯ", "ARRANCAR MOTOR"}},
        {"CONTINUE", {"ПРОДОЛЖИТЬ", "CONTINUAR"}},
        {"BOMB", {"БОМБА", "BOMBA"}},
        {"ROCKET", {"РАКЕТА", "COHETE"}},

        // ---- Update/system ----
        {"checking latest version…", {"проверка версии…", "comprobando versión…"}},
    };
    return dict;
}

// Translations are static storage — return a pointer that stays valid.
const char* Lookup(const char* english)
{
    const Dictionary& dict = GetDictionary();
    auto it = dict.find(english);
    if (it == dict.end()) return english;
    switch (g_language)
    {
        case WC_LANG_RUSSIAN: return it->second.ru;
        case WC_LANG_SPANISH: return it->second.es;
        default: return english;
    }
}

} // namespace

const char* WcTranslate(const char* english)
{
    if (english == nullptr) return english;
    if (g_language == WC_LANG_ENGLISH) return english;
    return Lookup(english);
}

void WcDrawTextImpl(const char* text, int posX, int posY, int fontSize, Color color)
{
    const char* drawn = WcTranslate(text);
    Font font = WcUiFont();
    if (font.texture.id != 0)
    {
        // DejaVu's base size is 32 — scale proportionally, tiny spacing tweak
        // keeps the rhythm of the original default-font layout.
        float scale = static_cast<float>(fontSize)/32.0f;
        DrawTextEx(font, drawn, {static_cast<float>(posX), static_cast<float>(posY)}, 32.0f*scale, 1.0f, color);
    }
    else
    {
        (DrawText)(drawn, posX, posY, fontSize, color);
    }
}

int WcMeasureTextImpl(const char* text, int fontSize)
{
    const char* measured = WcTranslate(text);
    Font font = WcUiFont();
    if (font.texture.id != 0)
    {
        float scale = static_cast<float>(fontSize)/32.0f;
        Vector2 size = MeasureTextEx(font, measured, 32.0f*scale, 1.0f);
        return static_cast<int>(size.x + 0.5f);
    }
    return (MeasureText)(measured, fontSize);
}
