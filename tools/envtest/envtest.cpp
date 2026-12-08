//  envtest.cpp -- host-side test of EnvTxt/EnvProfile; see run.sh. The levels.txt Rain answer is an approximation of the stock table.
#include "DLLmain.h"
#include "D2Client.h"
#include "EnvTxt.h"
#include "EnvProfile.h"
#include <string>
#include "EnvDefaults.inc"
static std::string gDir; static bool gUseFiles = true;
void *FOG_Alloc(int32_t n, const char *, int32_t, int32_t) { return malloc(n); }
int32_t FOG_Free(void *p, const char *, int32_t, int32_t) { free(p); return 1; }
HD2ARCHIVE D2WIN_GetArchive() { return nullptr; }
int32_t ARCHIVE_OpenFileOrTrace(void *, const char *n, void **ph, int32_t) {
  if (!gUseFiles) return 0; std::string s(n); auto p = s.rfind('\\'); std::string f = gDir + "/" + s.substr(p + 1);
  FILE *fp = fopen(f.c_str(), "rb"); *ph = fp; return fp != nullptr; }
void ARCHIVE_CloseFile(void *, void *h) { fclose((FILE *)h); }
uint32_t ARCHIVE_GetFileSize(void *, void *h, uint32_t *) { FILE *f=(FILE*)h; fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); return n; }
void ARCHIVE_ReadFile(void *, void *h, void *b, uint32_t n) { fread(b, 1, n, (FILE *)h); }
// levels.txt Rain: act1 outdoors 2..7, act3 76..83, act5 109..112,117,120,121 (approximation of the stock table for the test)
uint8_t D2COMMON_DATATBLS_GetRainFromLevelsTxt(int n) { return (n>=2&&n<=7)||(n>=76&&n<=83)||(n>=109&&n<=112)||n==117||n==120||n==121; }
uint8_t D2COMMON_DRLG_GetActNoFromLevelId(D2C_Levels l) { int n=l; return n<40?0:n<75?1:n<103?2:n<109?3:4; }
static void dump(const char *title) {
  printf("== %s: %d profiles\n", title, ENVPROFILE_GetCount());
  for (int i = 0; i < ENVPROFILE_GetCount(); ++i) { auto *p = ENVPROFILE_Get(i);
    printf("  %-11s style=%d count=%d+%d wind=%d+%d fog=%d tint=%d,%d,%d/%d%% sound=%d light=%d ph2=%d/%d ramp0=%d,%d,%d%+d\n", p->szName, p->nStyle, p->nCountMin, p->nCountRange,
      p->nWindMin, p->nWindRange, p->nFogAlpha, p->nTintRGB[0], p->nTintRGB[1], p->nTintRGB[2], p->nTintIntensity, p->nSound, p->nLightningRate, p->nPhaseMin[2], p->nPhaseRange[2],
      p->nRampRGB[0][0], p->nRampRGB[0][1], p->nRampRGB[0][2], p->nRamp[0]); }
  int lv[] = {1, 2, 3, 6, 17, 40, 41, 44, 76, 77, 79, 104, 107, 109, 117, 120, 121, 130};
  for (int l : lv) { auto *e = ENVPROFILE_GetLevel(l);
    if (!e) printf("  level %3d: none\n", l);
    else printf("  level %3d: %s / %s chance=%d forced=%d fade=%d\n", l, e->nProfile>=0?ENVPROFILE_Get(e->nProfile)->szName:"-", e->nAltProfile>=0?ENVPROFILE_Get(e->nAltProfile)->szName:"-", e->nChance, e->bForced, e->nFadeIn); }
}
static void dumpTable(const char *path, const char *def) {
  D2EnvTxtTableStrc *t = gUseFiles ? ENVTXT_Load(path) : ENVTXT_LoadFromMemory(def);
  if (!t) { printf("  %s: missing\n", path); return; }
  printf("  %s: %d rows x %d columns\n", path, t->nRows, t->nColumns);
  for (int r = 0; r < t->nRows; ++r) { printf("   "); for (int c = 0; c < t->nColumns; ++c) printf(" %s", ENVTXT_GetString(t, r, c)); printf("\n"); }
  ENVTXT_Free(t);
}
static void dumpLight() {
  dumpTable("DATA\\GLOBAL\\EXCEL\\EnvLevelLight.txt", gszEnvDefaultEnvLevelLightTxt);
  dumpTable("DATA\\GLOBAL\\EXCEL\\LightSources.txt", gszEnvDefaultLightSourcesTxt);
}
int main(int, char **argv) { gDir = argv[1];
  ENVPROFILE_Load(); dump("from files"); dumpLight(); ENVPROFILE_Unload();
  gUseFiles = false; ENVPROFILE_Load(); dump("compiled-in defaults"); dumpLight(); return 0; }
