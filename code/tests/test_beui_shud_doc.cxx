#include <catch2/catch_test_macros.hpp>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../cgame/superhud/superhud_private.h"
#include "../qcommon/qcommon.h"

extern "C" {
#include "../be_ui/screens/beui_shud.h"
}

#ifndef SHUD_HUD_DIR
#define SHUD_HUD_DIR "assets/hud"
#endif

static std::string ReadFile(const std::filesystem::path& p)
{
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

static std::vector<std::filesystem::path> HudFiles()
{
  std::vector<std::filesystem::path> out;
  for (auto& e : std::filesystem::directory_iterator(SHUD_HUD_DIR))
  {
    if (e.path().extension() == ".cfg")
    {
      out.push_back(e.path());
    }
  }
  return out;
}

static std::string Text()
{
  return std::string(shd.text, shd.len);
}

static bool Load(const std::string& s)
{
  return SHD_Load(s.c_str(), (int)s.size());
}

static std::string Own(int elem, int prop)
{
  char buf[512];
  return SHD_Own(elem, prop, buf, sizeof(buf)) ? buf : "<unset>";
}

struct ParsedElem
{
  std::string name;
  superhudConfig_t cfg;
};

/* its dictionaries are in the zone */
struct Parser
{
  Parser() { Com_InitZoneMemory(); CG_SHUDParserInit(); }
  ~Parser() { CG_SHUDParserTeardown(); }
};

/* the loop of CG_SHUDLoadConfigPrivate */
static bool ParseCgame(const std::string& text, std::vector<ParsedElem>& out)
{
  configFileInfo_t finfo{};
  superhudConfig_t def{};
  bool haveDef = false;

  Parser parser;
  if (!CG_SHUDFileInfoInit(&finfo, text.c_str()))
  {
    return false;
  }
  for (;;)
  {
    superhudConfigParseElement_t el = CG_SHUDFileInfoGetElementItem(&finfo);
    if (el.status == SUPERHUD_CONFIG_END_OF_FILE)
    {
      break;
    }
    if (el.status == SUPERHUD_CONFIG_WRONG_ELEMENT_NAME)
    {
      if (!CG_SHUDFileInfoSkipElementBody(&finfo)) return false;
      continue;
    }
    if (el.status != SUPERHUD_CONFIG_OK) return false;
    if (!Q_stricmp(el.item->name, "exec") || !Q_stricmp(el.item->name, "execute"))
    {
      superhudConfig_t ex{};
      if (CG_SHUDParseExecuteElement(&finfo, &ex) != SUPERHUD_CONFIG_OK) return false;
      continue;
    }
    ParsedElem pe;
    memset(&pe.cfg, 0, sizeof(pe.cfg));
    pe.name = el.item->name;
    bool isDef = !strcmp(el.item->name, "!default");
    if (!isDef && haveDef) pe.cfg = def;
    for (;;)
    {
      superhudConfigParseCommand_t cmd = CG_SHUDFileInfoGetCommandItem(&finfo);
      if (cmd.status == SUPERHUD_CONFIG_END_OF_ELEMENT) break;
      if (cmd.status != SUPERHUD_CONFIG_OK) return false;
      if (cmd.item->parse(&finfo, &pe.cfg) != SUPERHUD_CONFIG_OK) return false;
    }
    if (isDef)
    {
      def = pe.cfg;
      haveDef = true;
    }
    out.push_back(pe);
  }
  CG_SHUDFileInfoTeardown(&finfo);
  return true;
}

static bool NearNums(const std::string& value, const float* want, int n)
{
  float f[4];
  if (SHD_Floats(value.c_str(), f, 4) < n) return false;
  for (int i = 0; i < n; i++)
  {
    float d = f[i] - want[i];
    if (d > 0.001f || d < -0.001f) return false;
  }
  return true;
}

/* the document has the same elements with the same values, inherited ones too */
static void CompareWithCgame(const std::string& text, const std::string& what)
{
  std::vector<ParsedElem> parsed;
  INFO(what);
  REQUIRE(ParseCgame(text, parsed));
  {
    INFO(shd.error);
    REQUIRE(Load(text));
  }
  int loaded = 0;
  for (int i = 0; i < shd.numElems; i++)
  {
    if (shd.elems[i].loadIndex < 0) continue;
    REQUIRE(shd.elems[i].loadIndex == loaded);
    REQUIRE(loaded < (int)parsed.size());
    const ParsedElem& pe = parsed[loaded++];
    char name[64];
    char val[512];
    qboolean inh;

    SHD_ElemName(i, name, sizeof(name));
    INFO("element " << name << " #" << loaded);
    CHECK(Q_stricmp(name, pe.name.c_str()) == 0);

#define SAME_SET(prop, field) CHECK((SHD_Get(i, prop, val, sizeof(val), &inh) ? 1 : 0) == (pe.cfg.field.isSet ? 1 : 0))
    SAME_SET(SHP_RECT, rect);
    if (pe.cfg.rect.isSet) CHECK(NearNums(val, pe.cfg.rect.value, 4));
    SAME_SET(SHP_COLOR, color);
    if (pe.cfg.color.isSet && pe.cfg.color.value.type == SUPERHUD_COLOR_RGBA) CHECK(NearNums(val, pe.cfg.color.value.rgba, 4));
    SAME_SET(SHP_COLOR2, color2);
    SAME_SET(SHP_BGCOLOR, bgcolor);
    SAME_SET(SHP_BORDER, border);
    if (pe.cfg.border.isSet) CHECK(NearNums(val, pe.cfg.border.value, 4));
    SAME_SET(SHP_BORDERCOLOR, borderColor);
    SAME_SET(SHP_FONT, font);
    SAME_SET(SHP_FONTSIZE, fontsize);
    if (pe.cfg.fontsize.isSet) CHECK(NearNums(val, pe.cfg.fontsize.value, 1));
    SAME_SET(SHP_TEXTALIGN, textAlign);
    SAME_SET(SHP_ALIGNH, alignH);
    SAME_SET(SHP_ALIGNV, alignV);
    SAME_SET(SHP_TEXTSTYLE, textStyle);
    SAME_SET(SHP_TEXT, text);
    SAME_SET(SHP_IMAGE, image);
    SAME_SET(SHP_IMAGE2, image2);
    SAME_SET(SHP_DIRECTION, direction);
    SAME_SET(SHP_STYLE, style);
    SAME_SET(SHP_TIME, time);
    SAME_SET(SHP_FILL, fill);
    SAME_SET(SHP_MONOSPACE, monospace);
    SAME_SET(SHP_DOUBLEBAR, doublebar);
    SAME_SET(SHP_FADE, fade);
    SAME_SET(SHP_FADEDELAY, fadedelay);
    SAME_SET(SHP_ITTEAM, itTeam);
#undef SAME_SET
    if (pe.cfg.visflags.isSet) CHECK(SHD_Get(i, SHP_VISFLAGS, val, sizeof(val), &inh));
  }
  CHECK(loaded == (int)parsed.size());
}

TEST_CASE("SHUD editor: elements are those of cgame", "[beui][shud]")
{
  Parser parser;
  SHM_Init();
  const superHUDConfigElement_t* e = CG_SHUDAvailableElementsGet();
  for (; e->name; e++)
  {
    INFO(e->name);
    int i = SHM_FindElem(e->name, (int)strlen(e->name));
    CHECK(i >= 0);
    if (i >= 0 && e->create)
    {
      CHECK(shm_elems[i].kind != SHK_NONE);
    }
  }
  for (int i = 0; i < shm_numElems; i++)
  {
    INFO(shm_elems[i].name);
    const superHUDConfigElement_t* item = CG_SHUDFindConfigElementItem(shm_elems[i].name);
    CHECK(item);
    if (item && shm_elems[i].kind != SHK_NONE && shm_elems[i].kind != SHK_DEFAULT && shm_elems[i].kind != SHK_EXEC)
    {
      CHECK(item->create);
    }
  }
  for (int i = 0; i < SHP_COUNT; i++)
  {
    INFO(shm_props[i].name);
    CHECK(CG_SHUDFindConfigCommandItem(shm_props[i].name));
  }
}

TEST_CASE("SHUD editor: configs of the mod are read as cgame reads them", "[beui][shud]")
{
  auto files = HudFiles();
  REQUIRE(!files.empty());
  for (auto& f : files)
  {
    std::string text = ReadFile(f);
    CompareWithCgame(text, f.filename().string());
    CHECK(Text() == text);
  }
}

TEST_CASE("SHUD editor: a change touches only its piece", "[beui][shud]")
{
  for (auto& f : HudFiles())
  {
    std::string text = ReadFile(f);
    INFO(f.filename().string());
    REQUIRE(Load(text));
    int n = shd.numElems;
    for (int i = 0; i < n; i += 3)
    {
      INFO("element " << i);
      if (shd.elems[i].info < 0 || shm_elems[shd.elems[i].info].kind == SHK_EXEC) continue;
      /* every property can be set and is read back */
      const struct { int prop; const char* value; } sets[] = {
        { SHP_RECT, "1 2 3 4" }, { SHP_COLOR, "T" }, { SHP_COLOR, "0.5 0.25 0 1" }, { SHP_FONT, "sansman" },
        { SHP_FILL, "" }, { SHP_TEXTALIGN, "C" }, { SHP_VISFLAGS, "im !dead key8show" }, { SHP_MAXCHARS, "12" },
        { SHP_IMAGE, "\"gfx/2d/grad_left\"" }, { SHP_DIRECTION, "B" },
      };
      for (auto& s : sets)
      {
        std::string t = Text();
        bool was = Own(i, s.prop) != "<unset>";
        std::vector<std::string> values;
        for (int k = 0; k < SHP_COUNT; k++) values.push_back(Own(i, k));
        REQUIRE(SHD_Set(i, s.prop, s.value, 0));
        CHECK(Own(i, s.prop) == s.value);
        CHECK(shd.numElems == n);
        for (int k = 0; k < SHP_COUNT; k++)
        {
          if (k != s.prop && Own(i, k) != values[k]) FAIL(shm_props[k].name << " changed");
        }
        if (!was)
        {
          REQUIRE(SHD_Unset(i, s.prop, 0));
          CHECK(Own(i, s.prop) == "<unset>");
          REQUIRE(SHD_Undo());
        }
        if (Text() != t) REQUIRE(SHD_Undo());
        CHECK(Text() == t);
      }
    }
    CHECK(Text() == text);
    CHECK(!SHD_Dirty());
  }
}

TEST_CASE("SHUD editor: changed configs are still read by cgame", "[beui][shud]")
{
  for (auto& f : HudFiles())
  {
    std::string text = ReadFile(f);
    INFO(f.filename().string());
    REQUIRE(Load(text));
    for (int i = 0; i < shd.numElems; i++)
    {
      if (shd.elems[i].info < 0 || shm_elems[shd.elems[i].info].kind == SHK_EXEC) continue;
      SHD_Set(i, SHP_RECT, "10 20 30 40", 0);
      SHD_Set(i, SHP_COLOR2, "E", 0);
      SHD_Set(i, SHP_FILL, "", 0);
      if (i % 3 == 0) SHD_Unset(i, SHP_FONT, 0);
      if (i % 5 == 0) SHD_Set(i, SHP_VISFLAGS, "scoreshide", 0);
    }
    CompareWithCgame(Text(), f.filename().string() + " changed");
  }
}

TEST_CASE("SHUD editor: disable and enable", "[beui][shud]")
{
  for (auto& f : HudFiles())
  {
    std::string text = ReadFile(f);
    INFO(f.filename().string());
    REQUIRE(Load(text));
    int n = shd.numElems;
    for (int i = 0; i < n; i++)
    {
      if (shd.elems[i].info < 0 || shm_elems[shd.elems[i].info].kind == SHK_EXEC) continue;
      INFO("element " << i);
      bool on = shd.elems[i].enabled;
      std::string rect = Own(i, SHP_RECT);
      std::string vis = Own(i, SHP_VISFLAGS);
      REQUIRE(SHD_Enable(i, on ? qfalse : qtrue, 0));
      REQUIRE(shd.numElems == n);
      CHECK((bool)shd.elems[i].enabled != on);
      CHECK(Own(i, SHP_RECT) == rect);
      CHECK(Own(i, SHP_VISFLAGS) == vis);
      REQUIRE(SHD_Enable(i, on ? qtrue : qfalse, 0));
      REQUIRE(shd.numElems == n);
      CHECK(Own(i, SHP_RECT) == rect);
      REQUIRE(Load(text));
    }
    /* all off: cgame sees no elements */
    for (int i = 0; i < n; i++)
    {
      if (shd.elems[i].info >= 0 && shm_elems[shd.elems[i].info].kind != SHK_EXEC && shd.elems[i].enabled)
      {
        REQUIRE(SHD_Enable(i, qfalse, 0));
      }
    }
    std::vector<ParsedElem> parsed;
    ParseCgame(Text(), parsed);
    CHECK(parsed.empty());
  }
}

TEST_CASE("SHUD editor: add, duplicate, delete", "[beui][shud]")
{
  const std::string text = "# head\n!default { font id; }\nFPS { rect 1 2 3 4; } # note\nGameTime\n{\n\trect 5 6 7 8\n\tfill # x\n}\n";
  REQUIRE(Load(text));
  REQUIRE(shd.numElems == 3);
  CHECK(shd.elems[1].def == 0);
  CHECK(Own(2, SHP_RECT) == "5 6 7 8");

  int i = SHD_Add(SHM_FindElem("PlayerSpeed", 11), 1, "rect 9 9 0 0;", 0);
  REQUIRE(i == 2);
  CHECK(Text() == "# head\n!default { font id; }\nFPS { rect 1 2 3 4; } # note\nPlayerSpeed { rect 9 9 0 0; }\nGameTime\n{\n\trect 5 6 7 8\n\tfill # x\n}\n");
  REQUIRE(SHD_Delete(i, 0));
  CHECK(Text() == text);
  REQUIRE(SHD_Undo());
  REQUIRE(SHD_Undo());
  CHECK(Text() == text);
  CHECK(!SHD_Undo());
  REQUIRE(SHD_Redo());
  REQUIRE(SHD_Redo());
  CHECK(!SHD_Redo());
  CHECK(Text() == text);

  REQUIRE(Load(text));
  REQUIRE(SHD_Set(2, SHP_COLOR, "1 0 0 1", 0));
  CHECK(Own(2, SHP_FILL) == "");
  CHECK(Own(2, SHP_COLOR) == "1 0 0 1");
  REQUIRE(SHD_Enable(2, qfalse, 0));
  CHECK(Own(2, SHP_COLOR) == "1 0 0 1");
  REQUIRE(SHD_Set(2, SHP_TIME, "500", 0));
  CHECK(Own(2, SHP_TIME) == "500");
  REQUIRE(SHD_Enable(2, qtrue, 0));
  CompareWithCgame(Text(), "multi line");

  REQUIRE(Load("A1 { rect } FPS { rect 1 2 3 4 color T fill } GameTime { }"));
  REQUIRE(shd.numElems == 3);
  CHECK(shd.elems[0].info < 0);
  CHECK(Own(1, SHP_COLOR) == "T");
  REQUIRE(SHD_Enable(1, qfalse, 0));
  REQUIRE(shd.numElems == 3);
  CHECK(shd.elems[2].enabled);
  REQUIRE(SHD_Set(2, SHP_RECT, "1 1 1 1", 0));
  CompareWithCgame(Text(), "one line");

  /* a comment line inside survives */
  REQUIRE(Load("FPS {\n  # rect is here\n  rect 1 2 3 4;\n}\n"));
  REQUIRE(SHD_Enable(0, qfalse, 0));
  REQUIRE(shd.numElems == 1);
  CHECK(Own(0, SHP_RECT) == "1 2 3 4");
  REQUIRE(SHD_Enable(0, qtrue, 0));
  CHECK(Text() == "FPS {\n  # rect is here\n  rect 1 2 3 4;\n}\n");

  i = SHD_Duplicate(0, 0);
  REQUIRE(i == 1);
  CHECK(Own(1, SHP_RECT) == "1 2 3 4");

  /* a config that can not be read */
  CHECK(!Load("FPS { rect 1 2; }"));
  CHECK(shd.error[0]);
  CHECK(!Load("FPS { bogus 1; }"));
}

TEST_CASE("SHUD editor: undo steps", "[beui][shud]")
{
  REQUIRE(Load("FPS { rect 0 0 0 0; }\n"));
  for (int i = 1; i <= 5; i++)
  {
    REQUIRE(SHD_Set(0, SHP_RECT, va("%d 0 0 0", i), 7));
  }
  CHECK(SHD_UndoCount() == 1);
  SHD_UndoBreak();
  REQUIRE(SHD_Set(0, SHP_RECT, "9 0 0 0", 7));
  CHECK(SHD_UndoCount() == 2);
  REQUIRE(SHD_Undo());
  CHECK(Own(0, SHP_RECT) == "5 0 0 0");
  REQUIRE(SHD_Undo());
  CHECK(Own(0, SHP_RECT) == "0 0 0 0");
  CHECK(!SHD_Dirty());
  for (int i = 0; i < 60; i++)
  {
    REQUIRE(SHD_Set(0, SHP_RECT, va("%d 1 0 0", i), 0));
  }
  CHECK(SHD_UndoCount() == SHD_UNDO_MAX);
  while (SHD_Undo()) {}
  CHECK(Own(0, SHP_RECT) == va("%d 1 0 0", 59 - SHD_UNDO_MAX));
  int redone = 0;
  while (SHD_Redo()) redone++;
  CHECK(redone == SHD_UNDO_MAX);
  CHECK(Own(0, SHP_RECT) == "59 1 0 0");
}

TEST_CASE("SHUD editor: numbers", "[beui][shud]")
{
  char buf[32];
  SHD_Num(12.0f, buf, sizeof(buf));
  CHECK(!strcmp(buf, "12"));
  SHD_Num(-0.5f, buf, sizeof(buf));
  CHECK(!strcmp(buf, "-0.5"));
  SHD_Num(0.125f, buf, sizeof(buf));
  CHECK(!strcmp(buf, "0.125"));
  SHD_Num(-12.25f, buf, sizeof(buf));
  CHECK(!strcmp(buf, "-12.25"));
  SHD_Num(0.9999f, buf, sizeof(buf));
  CHECK(!strcmp(buf, "1"));
}
