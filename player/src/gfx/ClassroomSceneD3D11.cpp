#include "gfx/ClassroomSceneD3D11.h"

#include "audio/AudioEngine.h"

#include <d3dcompiler.h>
#include <dxgi1_3.h>
#include <nlohmann/json.hpp>
#include <wrl/client.h>

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <spine/spine.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <regex>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace ba {

namespace {

// Fixed shared classroom interior rect matching StudioUiHtml.h v0.1.1 (zero jump on switch).
constexpr float kStageBoundsX = -1440.0f;
constexpr float kStageBoundsY = -60.0f;
constexpr float kStageBoundsW = 2880.0f;
constexpr float kStageBoundsH = 1980.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kAronaHoloColor[3] = {0.18f, 0.84f, 1.0f};
constexpr float kPlanaHoloColor[3] = {1.0f, 0.28f, 0.85f};
constexpr size_t kMaxHoloTriCount = 16;

constexpr float kLookHoldSec = 0.180f;
constexpr float kLookDragPx = 8.0f;

struct HoloCompCB {
  float yRange[2];
  float mixAmt;
  float glowAmt;
  float color[3];
  float alphaAmt;
  float timeSec;
  float pad[3];
};

struct HoloTriCB {
  float camRect[4];  // camX, camY, viewW, viewH
  float color[3];
  float passIdx;
  float color2[3];
  float pad;
};

struct HoloTriVert {
  float x, y;
  float lx, ly;
  float alpha;
  float shade;
};

// Exact port of StudioUiHtml.h createHoloCompPipeline + createHoloTriPipeline
constexpr char kHoloHlsl[] = R"HLSL(
Texture2D gHoloTex : register(t0);
SamplerState gLinear : register(s0);

cbuffer HoloCompCB : register(b0) {
  float2 uYRange;
  float uMix;
  float uGlow;
  float3 uColor;
  float uAlpha;
  float uTime;
  float3 uPad0;
};

struct CompVSOut {
  float4 pos : SV_POSITION;
  float2 uv  : TEXCOORD0;
};

CompVSOut VSHoloComp(uint vid : SV_VertexID) {
  CompVSOut o;
  float2 p = float2((vid == 1) ? 3.0f : -1.0f, (vid == 2) ? -3.0f : 1.0f);
  o.pos = float4(p, 0.0f, 1.0f);
  o.uv = float2((p.x + 1.0f) * 0.5f, (1.0f - p.y) * 0.5f);
  return o;
}

float4 PSHoloComp(CompVSOut i) : SV_TARGET {
  float4 c = gHoloTex.Sample(gLinear, i.uv);
  if (c.a <= 0.003f) discard;
  float3 srcRgb = saturate(c.rgb / c.a);
  float glY = 1.0f - i.uv.y;
  float gradT = saturate((glY - uYRange.x) / max(uYRange.y - uYRange.x, 0.01f));
  float gCurve = smoothstep(0.12f, 0.92f, gradT);
  float3 botCol = saturate(uColor * float3(0.88f, 0.78f, 1.04f));
  float3 topCol = lerp(uColor, float3(1.0f, 1.0f, 1.0f), 0.44f);
  float3 gradCol = lerp(botCol, topCol, gCurve);
  float luma = dot(srcRgb, float3(0.299f, 0.587f, 0.114f));
  float3 holoBody = saturate(gradCol * (0.76f + 0.24f * luma + 0.18f * uGlow) + srcRgb * 0.22f);
  float hiMask = smoothstep(0.58f, 0.96f, luma);
  float3 overlayRgb = lerp(holoBody, float3(1.0f, 1.0f, 1.0f),
                           clamp(hiMask * 0.34f + gCurve * 0.36f, 0.0f, 0.78f));
  float3 outRgb = lerp(srcRgb, overlayRgb, uMix);
  float outA = c.a * uAlpha;
  return float4(outRgb * outA, outA);
}

cbuffer HoloTriCB : register(b0) {
  float4 uCamRect;
  float3 uTriColor;
  float uPass;
  float3 uTriColor2;
  float uTriPad;
};

struct TriVSIn {
  float2 pos   : POSITION;
  float2 local : TEXCOORD0;
  float alpha  : TEXCOORD1;
  float shade  : TEXCOORD2;
};

struct TriVSOut {
  float4 pos   : SV_POSITION;
  float2 local : TEXCOORD0;
  float alpha  : TEXCOORD1;
  float shade  : TEXCOORD2;
};

TriVSOut VSHoloTri(TriVSIn inp) {
  TriVSOut o;
  float nx = ((inp.pos.x - uCamRect.x) / max(uCamRect.z, 1.0f)) * 2.0f - 1.0f;
  float ny = ((inp.pos.y - uCamRect.y) / max(uCamRect.w, 1.0f)) * 2.0f - 1.0f;
  o.pos = float4(nx, ny, 0.5f, 1.0f);
  o.local = inp.local;
  o.alpha = inp.alpha;
  o.shade = inp.shade;
  return o;
}

float sdBaTriangle(float2 p) {
  float2 v0 = float2(-0.8660254f, -0.5f);
  float2 v1 = float2( 0.8660254f, -0.5f);
  float2 v2 = float2( 0.0f,        1.0f);
  float2 e0 = v1 - v0, e1 = v2 - v1, e2 = v0 - v2;
  float2 o0 = p - v0,  o1 = p - v1,  o2 = p - v2;
  float2 n0 = o0 - e0 * saturate(dot(o0, e0) / dot(e0, e0));
  float2 n1 = o1 - e1 * saturate(dot(o1, e1) / dot(e1, e1));
  float2 n2 = o2 - e2 * saturate(dot(o2, e2) / dot(e2, e2));
  float d2 = min(dot(n0, n0), min(dot(n1, n1), dot(n2, n2)));
  bool inside = (e0.x * o0.y - e0.y * o0.x >= 0.0f)
             && (e1.x * o1.y - e1.y * o1.x >= 0.0f)
             && (e2.x * o2.y - e2.y * o2.x >= 0.0f);
  return sqrt(d2) * (inside ? -1.0f : 1.0f);
}

float sdBaTriangleRounded(float2 p, float r) {
  float cr = clamp(r, 0.0f, 0.42f);
  float s = max(0.08f, 1.0f - cr * 2.0f);
  return sdBaTriangle(p / s) * s - cr;
}

float4 PSHoloTri(TriVSOut i) : SV_TARGET {
  float d = sdBaTriangleRounded(i.local, 0.04f);
  float3 baseCol = lerp(uTriColor, uTriColor2, saturate(i.shade * 0.72f));
  if (uPass < 0.5f) {
    float halo = exp(-max(d, 0.0f) * 2.15f) * 0.82f;
    if (halo <= 0.006f) discard;
    return float4(lerp(baseCol, float3(1.0f, 1.0f, 1.0f), 0.45f * halo), halo * i.alpha * 0.65f);
  }
  float cov = 1.0f - smoothstep(-0.018f, 0.018f, d);
  if (cov <= 0.004f) discard;
  float grad = saturate(0.48f + i.local.y * 0.42f + i.local.x * 0.22f);
  float rim = smoothstep(-0.11f, -0.004f, d) * 0.44f;
  float3 col = lerp(baseCol, float3(1.0f, 1.0f, 1.0f),
                    clamp(0.18f + grad * 0.48f + i.shade * 0.24f + rim, 0.0f, 0.96f));
  float glassAlpha = cov * i.alpha * (0.58f + grad * 0.36f + rim * 0.25f);
  return float4(col, clamp(glassAlpha, 0.0f, 0.96f));
}
)HLSL";

float TriHash(float n) {
  const float x = std::sin(n * 127.1f + 311.7f) * 43758.5453123f;
  return x - std::floor(x);
}

constexpr const char* kAronaIdles[] = {"Idle_00", "Idle_01", "Idle_02", "Idle_03"};
constexpr const char* kPlanaIdles[] = {"Idle_00", "Idle_01", "Idle_02", "Idle_03", "Idle_04"};

struct CloseTalkSpec {
  const char* voiceFile;
  const char* voiceNext;  // optional sequential 2nd clip
  const char* subtitle;
  const char* expression;
};

// Exact ordered talks from StudioUiHtml.h:L2552-L2563 (makeDefaultDevConfig).
constexpr CloseTalkSpec kAronaCloseTalks[] = {
    {"arona_work_talk_1.ogg", nullptr, "Manage tasks you need to complete from here!", "01"},
    {"arona_work_talk_2.ogg", nullptr, "Sensei! Pick a task. I'll back you up!", "02"},
    {"arona_work_talk_3.ogg", nullptr, "Here's everything on your docket. Adults have it rough, huh?", "05"},
    {"arona_work_talk_4.ogg", nullptr, "There's lots of work to do, but I know you can do it!", "03"},
    {"arona_work_talk_5.ogg", nullptr, "Take care of your health too. It's gotta take priority!", "10"},
    {"arona_work_talk_6.ogg", nullptr, "Oh... That's a lot of work.", "14"},
    {"arona_work_talk_7_1.ogg", "arona_work_talk_7_2.ogg", "You got this, Sensei!", "01"},
};

constexpr CloseTalkSpec kPlanaCloseTalks[] = {
    {"np0035_work_talk_1.ogg", nullptr, "You can manage the tasks you need to complete from here.", "01"},
    {"np0035_work_talk_2.ogg", nullptr, "Sensei. Please choose a task.", "02"},
    {"np0035_work_talk_3.ogg", nullptr, "These are the tasks to be completed. Good luck.", "16"},
    {"np0035_work_talk_4.ogg", nullptr,
     "I'm confused. I don't understand this behavior... Please don't poke me or I'll break down.", "07"},
    {"np0035_work_talk_5.ogg", nullptr,
     "Understood. You don't have much to do right now. You're bored.", "04"},
};

struct WorkInStepSpec {
  const char* voiceFile;
  const char* subtitle;
  const char* expression;
};

struct WorkInGroupSpec {
  WorkInStepSpec first;
  WorkInStepSpec second;  // second.voiceFile == nullptr when single-step
};

// Exact workInVoices from StudioUiHtml.h:L2318-L2325 & L2537-L2551.
constexpr WorkInGroupSpec kAronaWorkIn[] = {
    {{"arona_work_in_1.ogg", "Welcome back, Sensei! I've been waiting for you!", "01"}, {nullptr, nullptr, nullptr}},
    {{"arona_work_in_2.ogg", "It's time for work, Sensei!", "01"}, {nullptr, nullptr, nullptr}},
    {{"arona_work_in_3.ogg", "Any task you want to do in particular, Sensei?", "02"}, {nullptr, nullptr, nullptr}},
    {{"arona_work_in_4.ogg", "I can give you a hand with whatever you want!", "03"}, {nullptr, nullptr, nullptr}},
};

constexpr WorkInGroupSpec kPlanaWorkIn[] = {
    {{"np0035_work_in_1_1.ogg", "Connection confirmed.", "00"},
     {"np0035_work_in_1_2.ogg", "Sensei. I've been waiting for you.", "01"}},
    {{"np0035_work_in_2.ogg", "It's time for work, Sensei.", "00"}, {nullptr, nullptr, nullptr}},
    {{"np0035_work_in_3.ogg", "Any task you'd like to start in particular, Sensei?", "01"}, {nullptr, nullptr, nullptr}},
    {{"np0035_work_in_4.ogg", "I'm on standby... There are many tasks that need to be addressed.", "02"}, {nullptr, nullptr, nullptr}},
};

const std::unordered_map<std::string, std::string>& ClassroomSubtitlesMap() {
  static const std::unordered_map<std::string, std::string> kMap = {
      // Arona Daytime — Idle_00 (Sleep, solo & duo with Plana Idle_12/Idle_11)
      {"arona_work_sleep_in_1.ogg", "Zzz. Strawberry milk... Heeheehee."},
      {"arona_work_sleep_in_2.ogg", "Eat all that? No, I couldn't..."},
      {"arona_work_sleep_talk_1.ogg", "Sensei, you're so..."},
      {"arona_work_sleep_talk_2.ogg", "...Heeheehee."},
      {"arona_work_sleep_talk_3.ogg", "Zzz."},
      {"arona_work_sleep_talk_4.ogg", "Me? Doze off? Never... Zzz."},
      {"arona_work_sleep_talk_5.ogg", "Heehee. Yummy..."},
      {"arona_work_sleep_talk_6.ogg", "No, Sensei... You can't do that..."},
      {"arona_work_sleep_exit_1.ogg", "Wh-What? Huh?!"},
      {"arona_work_sleep_exit_2.ogg", "Ah?!"},
      {"arona_work_sleep_exit_3.ogg", "...Huh?"},
      {"np0035_work_aronasleeppeek_in_1_2.ogg", "Are you sleeping...?"},
      {"np0035_work_aronasleeppeek_in_2_2.ogg", "You're sleeping..."},
      {"np0035_work_aronasleepsit_in_1_2.ogg", "Strawberry milk...?"},
      {"np0035_work_aronasleepsit_in_2_2.ogg", "It's time to get going..."},
      // Arona Daytime — Idle_01 (Watch)
      {"arona_work_watch_in_1.ogg", "Another day means another clear sky."},
      {"arona_work_watch_in_2.ogg", "Hmm... Maybe it'll rain."},
      {"arona_work_watch_talk_1.ogg", "I wonder what's out there..."},
      {"arona_work_watch_talk_3.ogg", "...Hmm."},
      {"arona_work_watch_exit_1.ogg", "Ah!"},
      {"arona_work_watch_exit_2.ogg", "Huh?"},
      // Arona Daytime — Idle_02 (Sit)
      {"arona_work_sit_in_1.ogg", "Mm-hmm... \xE2\x99\xAC"},
      {"arona_work_sit_talk_1.ogg", "Lalala! \xE2\x99\xAA"},
      {"arona_work_sit_talk_2.ogg", "Hmm hmm hmm... \xE2\x99\xA9"},
      {"arona_work_sit_talk_3.ogg", "Oh, I wonder what today will bring! \xE2\x99\xAC"},
      {"arona_work_sit_exit_1.ogg", "Eh?"},
      {"arona_work_sit_exit_2.ogg", "Huh?"},
      {"arona_work_sit_exit_3.ogg", "Ah!"},
      // Arona Daytime — Idle_03 (Watering)
      {"arona_work_watering_in_1.ogg", "Grow nice and big, okay?"},
      {"arona_work_watering_talk_1.ogg", "Here's some water for you."},
      {"arona_work_watering_talk_2.ogg", "I wonder what kind of flower will bloom?"},
      {"arona_work_watering_exit_1.ogg", "Huh?"},
      // Plana Nighttime — Idle_00 (Cabinet)
      {"np0035_work_cabinet_in_1.ogg", "This place is..."},
      {"np0035_work_cabinet_in_2.ogg", "...I see."},
      {"np0035_work_cabinet_talk_1.ogg", "Hmm, indeed."},
      {"np0035_work_cabinet_talk_2.ogg", "Hmm... That's how it works."},
      {"np0035_work_cabinet_exit_1.ogg", "Oh."},
      // Plana Nighttime — Idle_01 (Sit, solo & duo with Arona Idle_11)
      {"np0035_work_sit_in_1.ogg", "Um..."},
      {"np0035_work_sit_in_2.ogg", "Um..."},
      {"np0035_work_sit_exit_1.ogg", "Oh!"},
      {"arona_work_planasitpeek_in_1_1.ogg", "*staaare*"},
      {"np0035_work_planasitpeek_in_1_2.ogg", "Um..."},
      {"np0035_work_planasitpeek_talk_1.ogg", "We're being watched."},
      {"np0035_work_planasitpeek_talk_2.ogg", "This is tricky."},
      {"np0035_work_planasitpeek_exit_1.ogg", "Ah."},
      // Plana Nighttime — Idle_02 (Umbrella)
      {"np0035_work_umbrella_in_1.ogg", "When it rains..."},
      {"np0035_work_umbrella_talk_1.ogg", "This could be helpful."},
      {"np0035_work_umbrella_talk_2.ogg", "I'll also..."},
      {"np0035_work_umbrella_exit_1.ogg", "Ah."},
      // Plana Nighttime — Idle_03 (WatchSky, duo)
      {"arona_work_planawatchsky_in_1_1.ogg", "Do you see that, Plana?"},
      {"np0035_work_planawatchsky_in_1_2.ogg", "You mean that?"},
      {"arona_work_planawatchsky_in_1_3.ogg", "Yes! That!"},
      {"arona_work_planawatchsky_talk_1_1.ogg", "What about that over there?"},
      {"np0035_work_planawatchsky_talk_1_2.ogg", "Um..."},
      {"np0035_work_planawatchsky_exit_1.ogg", "...Oh."},
      // Plana Nighttime — Idle_04 (WatchPot, duo)
      {"arona_work_watchpot_in_1.ogg", "Hmm..."},
      {"arona_work_watchpot_talk_1.ogg", "I wonder when it'll sprout..."},
      {"np0035_work_watchpot_talk_1.ogg", "Let's keep watching over it a little longer."},
      {"np0035_work_watchpot_exit_1.ogg", "Ah."},
  };
  return kMap;
}

struct IdleVoiceProfile {
  std::vector<std::vector<std::string>> inPool;
  std::vector<std::vector<std::string>> talkPool;
  std::vector<std::string> exitPool;
  std::vector<std::string> followUpPool;
  float inDelayMinSec = 1.0f;
  float inDelayMaxSec = 2.0f;
  float talkDelaySec = 1.0f;
  float seqGapSec = 0.35f;
  int loopMin = 2;
  int loopMax = 3;
};

IdleVoiceProfile ResolveIdleVoiceProfile(bool isPlana,
                                         const std::string& idleAnim,
                                         const std::string& compAnim) {
  IdleVoiceProfile p;
  if (!isPlana) {
    if (idleAnim == "Idle_00") {
      p.inPool = {{"arona_work_sleep_in_1.ogg"}, {"arona_work_sleep_in_2.ogg"}};
      p.talkPool = {{"arona_work_sleep_talk_1.ogg"}, {"arona_work_sleep_talk_2.ogg"},
                    {"arona_work_sleep_talk_3.ogg"}, {"arona_work_sleep_talk_4.ogg"},
                    {"arona_work_sleep_talk_5.ogg"}, {"arona_work_sleep_talk_6.ogg"}};
      p.exitPool = {"arona_work_sleep_exit_1.ogg", "arona_work_sleep_exit_2.ogg",
                    "arona_work_sleep_exit_3.ogg"};
      p.inDelayMinSec = 2.0f;
      p.inDelayMaxSec = 4.0f;
      p.talkDelaySec = 4.0f;
      if (compAnim == "Idle_12") {
        p.followUpPool = {"np0035_work_aronasleeppeek_in_1_2.ogg",
                          "np0035_work_aronasleeppeek_in_2_2.ogg"};
      } else if (compAnim == "Idle_11") {
        p.followUpPool = {"np0035_work_aronasleepsit_in_1_2.ogg",
                          "np0035_work_aronasleepsit_in_2_2.ogg"};
      }
    } else if (idleAnim == "Idle_01") {
      p.inPool = {{"arona_work_watch_in_1.ogg"}, {"arona_work_watch_in_2.ogg"}};
      p.talkPool = {{"arona_work_watch_talk_1.ogg"}, {"arona_work_watch_talk_3.ogg"}};
      p.exitPool = {"arona_work_watch_exit_1.ogg", "arona_work_watch_exit_2.ogg"};
    } else if (idleAnim == "Idle_02") {
      p.inPool = {{"arona_work_sit_in_1.ogg"}};
      p.talkPool = {{"arona_work_sit_talk_1.ogg"}, {"arona_work_sit_talk_2.ogg"},
                    {"arona_work_sit_talk_3.ogg"}};
      p.exitPool = {"arona_work_sit_exit_1.ogg", "arona_work_sit_exit_2.ogg",
                    "arona_work_sit_exit_3.ogg"};
    } else if (idleAnim == "Idle_03") {
      p.inPool = {{"arona_work_watering_in_1.ogg"}};
      p.talkPool = {{"arona_work_watering_talk_1.ogg"}, {"arona_work_watering_talk_2.ogg"}};
      p.exitPool = {"arona_work_watering_exit_1.ogg"};
    }
  } else {
    if (idleAnim == "Idle_00") {
      p.inPool = {{"np0035_work_cabinet_in_1.ogg"}, {"np0035_work_cabinet_in_2.ogg"}};
      p.talkPool = {{"np0035_work_cabinet_talk_1.ogg"}, {"np0035_work_cabinet_talk_2.ogg"}};
      p.exitPool = {"np0035_work_cabinet_exit_1.ogg"};
    } else if (idleAnim == "Idle_01") {
      if (compAnim == "Idle_11") {
        p.inPool = {{"arona_work_planasitpeek_in_1_1.ogg", "np0035_work_planasitpeek_in_1_2.ogg"}};
        p.talkPool = {{"np0035_work_planasitpeek_talk_1.ogg"},
                      {"np0035_work_planasitpeek_talk_2.ogg"}};
        p.exitPool = {"np0035_work_planasitpeek_exit_1.ogg"};
      } else {
        p.inPool = {{"np0035_work_sit_in_1.ogg"}, {"np0035_work_sit_in_2.ogg"}};
        p.talkPool = {{"np0035_work_sit_in_1.ogg"}, {"np0035_work_sit_in_2.ogg"}};
        p.exitPool = {"np0035_work_sit_exit_1.ogg"};
      }
    } else if (idleAnim == "Idle_02") {
      p.inPool = {{"np0035_work_umbrella_in_1.ogg"}};
      p.talkPool = {{"np0035_work_umbrella_talk_1.ogg"}, {"np0035_work_umbrella_talk_2.ogg"}};
      p.exitPool = {"np0035_work_umbrella_exit_1.ogg"};
    } else if (idleAnim == "Idle_03") {
      p.inPool = {{"arona_work_planawatchsky_in_1_1.ogg", "np0035_work_planawatchsky_in_1_2.ogg",
                   "arona_work_planawatchsky_in_1_3.ogg"}};
      p.talkPool = {{"arona_work_planawatchsky_talk_1_1.ogg",
                     "np0035_work_planawatchsky_talk_1_2.ogg"}};
      p.exitPool = {"np0035_work_planawatchsky_exit_1.ogg"};
    } else if (idleAnim == "Idle_04") {
      p.inPool = {{"arona_work_watchpot_in_1.ogg"}};
      p.talkPool = {{"arona_work_watchpot_talk_1.ogg", "np0035_work_watchpot_talk_1.ogg"}};
      p.exitPool = {"np0035_work_watchpot_exit_1.ogg"};
    }
  }
  return p;
}

std::string PathToUtf8(const fs::path& p) {
  const std::u8string u8 = p.u8string();
  return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::string ToLowerAscii(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return s;
}

bool StartsWith(const std::string& s, const char* prefix) {
  const size_t len = std::strlen(prefix);
  return s.size() >= len && s.compare(0, len, prefix) == 0;
}

bool IsMouthIdentifier(const std::string& name) {
  static const std::regex kMouthRe(R"(^(?:mouse|mouth)(?:_\d+)?$)", std::regex_constants::icase);
  return std::regex_match(name, kMouthRe);
}

bool IsFurnitureSlotName(const std::string& slotName) {
  const std::string low = ToLowerAscii(slotName);
  if (low.find("wateringpot") != std::string::npos) return false;
  static const std::regex kFurnitureRe(R"((?:^|_)(?:desk|chair|pot\d*|pot_night)(?:$|_))");
  return std::regex_search(low, kFurnitureRe);
}

// Plana nighttime duo Arona slot classifier (Spec Section 3.6).
bool IsPlanaNighttimeAronaSlot(const std::string& name) {
  if (StartsWith(name, "G_01_") || StartsWith(name, "E_00_")) return true;
  if (StartsWith(name, "F_01")) {
    if (StartsWith(name, "F_01_00_") || name == "F_01_L_Hand" || name == "F_01B_L_Hand" ||
        name == "F_01_Light_00") {
      return false;
    }
    return true;
  }
  if (StartsWith(name, "F_00")) {
    if (name == "F_00_0_LIGHT_01") return true;
    if (StartsWith(name, "F_00_0_") || StartsWith(name, "F_00Hand")) return false;
    return true;
  }
  return false;
}

void BuildOrtho2d(float left, float bottom, float width, float height, float out[16]) {
  const float right = left + std::max(1.0f, width);
  const float top = bottom + std::max(1.0f, height);
  std::memset(out, 0, sizeof(float) * 16);
  out[0] = 2.0f / (right - left);
  out[5] = 2.0f / (top - bottom);
  out[12] = -(right + left) / (right - left);
  out[13] = -(top + bottom) / (top - bottom);
  out[14] = 0.5f;
  out[15] = 1.0f;
}

bool PointInTriangle(float px, float py,
                     float ax, float ay,
                     float bx, float by,
                     float cx, float cy) {
  const float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
  const float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
  const float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
  const bool hasNeg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
  const bool hasPos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
  return !(hasNeg && hasPos);
}

spine::TrackEntry* PlayAnimationIfExists(spine::AnimationState* state,
                                         spine::SkeletonData* data,
                                         size_t track,
                                         const std::string& name,
                                         bool loop) {
  if (!state || !data || name.empty()) return nullptr;
  spine::Animation* anim = data->findAnimation(name.c_str());
  if (!anim) return nullptr;
  return state->setAnimation(track, anim, loop);
}

bool PointInRect(float px, float py, float x, float y, float w, float h) {
  return px >= x && px <= (x + w) && py >= y && py <= (y + h);
}

}  // namespace

ClassroomSceneD3D11::ClassroomSceneD3D11()
    : m_aronaFraming(MakeDefaultFramingConfig(false)),
      m_planaFraming(MakeDefaultFramingConfig(true)),
      m_framing(m_aronaFraming),
      m_rng(static_cast<uint32_t>(
          std::chrono::steady_clock::now().time_since_epoch().count())) {}

ClassroomSceneD3D11::~ClassroomSceneD3D11() { Shutdown(); }

std::unordered_map<std::string, ClassroomBubbleOffset>
ClassroomSceneD3D11::MakeDefaultClassroomBubbles(bool isPlana) {
  std::unordered_map<std::string, ClassroomBubbleOffset> out;
  auto setAll = [&](std::initializer_list<const char*> files, const char* side, float x, float y) {
    for (const char* f : files) out[f] = ClassroomBubbleOffset{side, x, y};
  };
  if (isPlana) {
    setAll({"np0035_work_cabinet_in_1.ogg", "np0035_work_cabinet_in_2.ogg",
            "np0035_work_cabinet_talk_1.ogg", "np0035_work_cabinet_talk_2.ogg",
            "np0035_work_cabinet_exit_1.ogg"},
           "auto", 16.0f, -16.0f);
    setAll({"np0035_work_sit_in_1.ogg", "np0035_work_sit_in_2.ogg", "np0035_work_sit_exit_1.ogg",
            "np0035_work_planasitpeek_in_1_2.ogg", "np0035_work_planasitpeek_talk_1.ogg",
            "np0035_work_planasitpeek_talk_2.ogg", "np0035_work_planasitpeek_exit_1.ogg"},
           "auto", -64.0f, -16.0f);
    setAll({"arona_work_planasitpeek_in_1_1.ogg"}, "right", 232.0f, -140.0f);
    setAll({"arona_work_planawatchsky_in_1_1.ogg", "arona_work_planawatchsky_in_1_3.ogg",
            "arona_work_planawatchsky_talk_1_1.ogg"},
           "right", 40.0f, -24.0f);
    setAll({"np0035_work_planawatchsky_in_1_2.ogg", "np0035_work_planawatchsky_talk_1_2.ogg"},
           "left", -60.0f, -44.0f);
    setAll({"np0035_work_planawatchsky_exit_1.ogg"}, "auto", -60.0f, -44.0f);
  } else {
    setAll({"arona_work_sleep_in_1.ogg", "arona_work_sleep_in_2.ogg",
            "arona_work_sleep_talk_1.ogg", "arona_work_sleep_talk_2.ogg",
            "arona_work_sleep_talk_3.ogg", "arona_work_sleep_talk_4.ogg",
            "arona_work_sleep_talk_5.ogg", "arona_work_sleep_talk_6.ogg",
            "arona_work_sleep_exit_1.ogg", "arona_work_sleep_exit_2.ogg",
            "arona_work_sleep_exit_3.ogg"},
           "auto", 244.0f, -132.0f);
    setAll({"np0035_work_aronasleeppeek_in_1_2.ogg", "np0035_work_aronasleeppeek_in_2_2.ogg"},
           "auto", 392.0f, -380.0f);
    setAll({"np0035_work_aronasleepsit_in_1_2.ogg", "np0035_work_aronasleepsit_in_2_2.ogg"},
           "auto", 475.0f, -268.0f);
    setAll({"arona_work_watch_in_1.ogg", "arona_work_watch_in_2.ogg",
            "arona_work_watch_talk_1.ogg", "arona_work_watch_talk_3.ogg",
            "arona_work_watch_exit_1.ogg", "arona_work_watch_exit_2.ogg"},
           "auto", 36.0f, -44.0f);
    setAll({"arona_work_sit_in_1.ogg", "arona_work_sit_talk_1.ogg", "arona_work_sit_talk_2.ogg",
            "arona_work_sit_talk_3.ogg", "arona_work_sit_exit_1.ogg",
            "arona_work_sit_exit_2.ogg", "arona_work_sit_exit_3.ogg"},
           "auto", 12.0f, -136.0f);
    setAll({"arona_work_watering_in_1.ogg", "arona_work_watering_talk_1.ogg",
            "arona_work_watering_talk_2.ogg", "arona_work_watering_exit_1.ogg"},
           "right", 44.0f, -144.0f);
  }
  return out;
}

ClassroomFramingConfig ClassroomSceneD3D11::MakeDefaultFramingConfig(bool isPlana) {
  ClassroomFramingConfig cfg{};
  cfg.closeupBubbleX = isPlana ? 40.0f : 0.0f;
  cfg.closeupBubbleY = 0.0f;
  cfg.classroomBubbles = MakeDefaultClassroomBubbles(isPlana);
  if (isPlana) {
    cfg.workIns = {
        {"np0035_work_in_1_1.ogg", "", "00", "Connection confirmed.", "1"},
        {"np0035_work_in_1_2.ogg", "", "01", "Sensei. I've been waiting for you.", "1"},
        {"np0035_work_in_2.ogg", "", "00", "It's time for work, Sensei.", ""},
        {"np0035_work_in_3.ogg", "", "01", "Any task you'd like to start in particular, Sensei?", ""},
        {"np0035_work_in_4.ogg", "", "02", "I'm on standby... There are many tasks that need to be addressed.", ""},
    };
    for (const auto& t : kPlanaCloseTalks) {
      cfg.talks.push_back({t.voiceFile ? t.voiceFile : "", t.voiceNext ? t.voiceNext : "",
                           t.expression ? t.expression : "", t.subtitle ? t.subtitle : "", ""});
    }
  } else {
    cfg.workIns = {
        {"arona_work_in_1.ogg", "", "01", "Welcome back, Sensei! I've been waiting for you!", ""},
        {"arona_work_in_2.ogg", "", "01", "It's time for work, Sensei!", ""},
        {"arona_work_in_3.ogg", "", "02", "Any task you want to do in particular, Sensei?", ""},
        {"arona_work_in_4.ogg", "", "03", "I can give you a hand with whatever you want!", ""},
    };
    for (const auto& t : kAronaCloseTalks) {
      cfg.talks.push_back({t.voiceFile ? t.voiceFile : "", t.voiceNext ? t.voiceNext : "",
                           t.expression ? t.expression : "", t.subtitle ? t.subtitle : "", ""});
    }
  }
  return cfg;
}

std::vector<std::string> ClassroomSceneD3D11::GetThemeIdles(bool isPlana) {
  std::vector<std::string> out;
  if (isPlana) {
    for (const char* s : kPlanaIdles) out.emplace_back(s);
  } else {
    for (const char* s : kAronaIdles) out.emplace_back(s);
  }
  return out;
}

std::vector<std::string> ClassroomSceneD3D11::GetThemeExpressions(bool isPlana) {
  std::vector<std::string> out;
  const int count = isPlana ? 21 : 33;
  for (int i = 0; i < count; ++i) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%02d", i);
    out.emplace_back(buf);
  }
  out.emplace_back("99");
  return out;
}

std::vector<std::string> ClassroomSceneD3D11::GetThemeVoices(bool isPlana) {
  if (isPlana) {
    return {
        "np0035_work_in_1_1.ogg", "np0035_work_in_1_2.ogg", "np0035_work_in_2.ogg",
        "np0035_work_in_3.ogg", "np0035_work_in_4.ogg",
        "np0035_work_cabinet_in_1.ogg", "np0035_work_cabinet_in_2.ogg",
        "np0035_work_cabinet_talk_1.ogg", "np0035_work_cabinet_talk_2.ogg",
        "np0035_work_cabinet_exit_1.ogg",
        "np0035_work_umbrella_in_1.ogg", "np0035_work_umbrella_talk_1.ogg",
        "np0035_work_umbrella_talk_2.ogg", "np0035_work_umbrella_exit_1.ogg",
        "np0035_work_planawatchsky_in_1_2.ogg", "np0035_work_planawatchsky_talk_1_2.ogg",
        "np0035_work_planawatchsky_exit_1.ogg",
        "np0035_work_watchpot_talk_1.ogg", "np0035_work_watchpot_exit_1.ogg",
        "np0035_work_planasitpeek_in_1_2.ogg", "np0035_work_planasitpeek_talk_1.ogg",
        "np0035_work_planasitpeek_talk_2.ogg", "np0035_work_planasitpeek_exit_1.ogg",
        "np0035_work_sit_in_1.ogg", "np0035_work_sit_in_2.ogg",
        "np0035_work_sit_exit_1.ogg", "np0035_work_sit_talk_1.ogg",
        "np0035_work_talk_1.ogg", "np0035_work_talk_2.ogg", "np0035_work_talk_3.ogg",
        "np0035_work_talk_4.ogg", "np0035_work_talk_5.ogg",
    };
  }
  return {
      "arona_work_in_1.ogg", "arona_work_in_2.ogg", "arona_work_in_3.ogg", "arona_work_in_4.ogg",
      "arona_work_sleep_in_1.ogg", "arona_work_sleep_in_2.ogg",
      "arona_work_sleep_talk_1.ogg", "arona_work_sleep_talk_2.ogg",
      "arona_work_sleep_talk_3.ogg", "arona_work_sleep_talk_4.ogg",
      "arona_work_sleep_talk_5.ogg", "arona_work_sleep_talk_6.ogg",
      "arona_work_sleep_exit_1.ogg", "arona_work_sleep_exit_2.ogg", "arona_work_sleep_exit_3.ogg",
      "arona_work_watch_in_1.ogg", "arona_work_watch_in_2.ogg",
      "arona_work_watch_talk_1.ogg", "arona_work_watch_talk_3.ogg",
      "arona_work_watch_exit_1.ogg", "arona_work_watch_exit_2.ogg",
      "arona_work_watering_in_1.ogg", "arona_work_watering_talk_1.ogg",
      "arona_work_watering_talk_2.ogg", "arona_work_watering_exit_1.ogg",
      "arona_work_sit_in_1.ogg", "arona_work_sit_exit_1.ogg",
      "arona_work_sit_exit_2.ogg", "arona_work_sit_exit_3.ogg",
      "arona_work_sit_talk_1.ogg", "arona_work_sit_talk_2.ogg", "arona_work_sit_talk_3.ogg",
      "arona_work_talk_1.ogg", "arona_work_talk_2.ogg", "arona_work_talk_3.ogg",
      "arona_work_talk_4.ogg", "arona_work_talk_5.ogg", "arona_work_talk_6.ogg",
      "arona_work_talk_7_1.ogg", "arona_work_talk_7_2.ogg",
  };
}

std::vector<ClassroomVoiceCatalogItem> ClassroomSceneD3D11::GetThemeClassroomVoices(bool isPlana) {
  std::vector<ClassroomVoiceCatalogItem> out;
  std::unordered_set<std::string> seen;
  const auto& subs = ClassroomSubtitlesMap();
  auto pushFile = [&](const std::string& pose, const std::string& f) {
    if (f.empty() || seen.contains(f)) return;
    auto it = subs.find(f);
    if (it == subs.end()) return;
    seen.insert(f);
    out.push_back({pose, f, it->second});
  };
  auto pushProfile = [&](const std::string& pose, const IdleVoiceProfile& prof) {
    for (const auto& seq : prof.inPool) for (const auto& f : seq) pushFile(pose, f);
    for (const auto& seq : prof.talkPool) for (const auto& f : seq) pushFile(pose, f);
    for (const auto& f : prof.exitPool) pushFile(pose, f);
    for (const auto& f : prof.followUpPool) pushFile(pose, f);
  };
  for (const auto& idle : GetThemeIdles(isPlana)) {
    pushProfile(idle, ResolveIdleVoiceProfile(isPlana, idle, ""));
    if (!isPlana && idle == "Idle_00") {
      pushProfile("Idle_00+Idle_12", ResolveIdleVoiceProfile(false, idle, "Idle_12"));
      pushProfile("Idle_00+Idle_11", ResolveIdleVoiceProfile(false, idle, "Idle_11"));
    } else if (isPlana && idle == "Idle_01") {
      pushProfile("Idle_01+Idle_11", ResolveIdleVoiceProfile(true, idle, "Idle_11"));
    }
  }
  return out;
}

size_t ClassroomSceneD3D11::GetClassroomBubbleCount(bool isPlana) const {
  return (isPlana ? m_planaFraming : m_aronaFraming).classroomBubbles.size();
}

bool ClassroomSceneD3D11::LoadDevToolsConfig(const fs::path& devtoolsJsonPath) {
  m_aronaFraming = MakeDefaultFramingConfig(false);
  m_planaFraming = MakeDefaultFramingConfig(true);
  m_hasDevToolsOverrides = false;

  auto readNum = [](const nlohmann::json& obj, const char* key, float& dst) {
    if (auto it = obj.find(key); it != obj.end() && it->is_number()) {
      dst = it->get<float>();
    }
  };
  auto sanitizeSide = [](const nlohmann::json& obj, const char* key, std::string& dst) {
    if (auto it = obj.find(key); it != obj.end() && it->is_string()) {
      const std::string v = it->get<std::string>();
      dst = (v == "left" || v == "right") ? v : "auto";
    }
  };
  auto mergeTheme = [&](ClassroomFramingConfig& dst, const nlohmann::json& raw) {
    if (!raw.is_object()) return;
    if (auto st = raw.find("stage"); st != raw.end() && st->is_object()) {
      if (auto id = st->find("idle"); id != st->end() && id->is_string()) {
        dst.stageIdle = id->get<std::string>();
      }
      readNum(*st, "zoom", dst.stageZoom);
      readNum(*st, "offsetX", dst.stageOffsetX);
      readNum(*st, "offsetY", dst.stageOffsetY);
      readNum(*st, "timeScale", dst.stageTimeScale);
      if (auto fps = st->find("targetFps"); fps != st->end() && fps->is_number()) {
        dst.stageTargetFps = std::clamp(static_cast<int>(std::lround(fps->get<double>())), 15, 60);
      }
      readNum(*st, "holoDurationMs", dst.holoDurationMs);
      readNum(*st, "holoGlow", dst.holoGlow);
      sanitizeSide(*st, "bubbleSide", dst.stageBubbleSide);
      readNum(*st, "bubbleX", dst.stageBubbleX);
      readNum(*st, "bubbleY", dst.stageBubbleY);
      dst.stageTimeScale = std::clamp(dst.stageTimeScale, 0.2f, 2.0f);
      dst.holoDurationMs = std::clamp(dst.holoDurationMs, 400.0f, 2400.0f);
      dst.holoGlow = std::clamp(dst.holoGlow, 0.0f, 2.0f);
    }
    if (auto cu = raw.find("closeup"); cu != raw.end() && cu->is_object()) {
      readNum(*cu, "scale", dst.closeupScale);
      readNum(*cu, "offsetX", dst.closeupOffsetX);
      readNum(*cu, "offsetY", dst.closeupOffsetY);
      readNum(*cu, "eyeStrength", dst.closeupEyeStrength);
      readNum(*cu, "patStrength", dst.closeupPatStrength);
      readNum(*cu, "bubbleX", dst.closeupBubbleX);
      readNum(*cu, "bubbleY", dst.closeupBubbleY);
      dst.closeupEyeStrength = std::clamp(dst.closeupEyeStrength, 0.0f, 1.5f);
      dst.closeupPatStrength = std::clamp(dst.closeupPatStrength, 0.0f, 1.5f);
      if (auto sb = cu->find("showBubble"); sb != cu->end() && sb->is_boolean()) {
        dst.closeupShowBubble = sb->get<bool>();
      }
    }
    if (auto hb = raw.find("hitboxes"); hb != raw.end() && hb->is_object()) {
      if (auto sh = hb->find("show"); sh != hb->end() && sh->is_boolean()) {
        dst.hitboxesShow = sh->get<bool>();
      }
      if (auto p = hb->find("pat"); p != hb->end() && p->is_object()) {
        readNum(*p, "x", dst.patX);
        readNum(*p, "y", dst.patY);
        readNum(*p, "w", dst.patW);
        readNum(*p, "h", dst.patH);
      }
      if (auto t = hb->find("talk"); t != hb->end() && t->is_object()) {
        readNum(*t, "x", dst.talkX);
        readNum(*t, "y", dst.talkY);
        readNum(*t, "w", dst.talkW);
        readNum(*t, "h", dst.talkH);
      }
    }
    if (auto vc = raw.find("voice"); vc != raw.end() && vc->is_object()) {
      readNum(*vc, "volume", dst.voiceVolume);
      dst.voiceVolume = std::clamp(dst.voiceVolume, 0.0f, 1.0f);
      if (auto mu = vc->find("muted"); mu != vc->end() && mu->is_boolean()) {
        dst.voiceMuted = mu->get<bool>();
      }
    }
    auto parseEntries = [](const nlohmann::json& arr, std::vector<ClassroomVoiceEntry>& out) {
      if (!arr.is_array() || arr.empty()) return;
      std::vector<ClassroomVoiceEntry> parsed;
      for (const auto& item : arr) {
        if (!item.is_object()) continue;
        ClassroomVoiceEntry e;
        if (item.contains("voice") && item["voice"].is_string()) e.voice = item["voice"].get<std::string>();
        if (e.voice == "arona_work_in_3_1.ogg" || e.voice == "arona_work_in_3_2.ogg") continue;
        if (item.contains("voiceNext") && item["voiceNext"].is_string()) e.voiceNext = item["voiceNext"].get<std::string>();
        if (item.contains("expression") && item["expression"].is_string()) e.expression = item["expression"].get<std::string>();
        if (item.contains("text") && item["text"].is_string()) e.text = item["text"].get<std::string>();
        if (item.contains("group") && item["group"].is_string()) e.group = item["group"].get<std::string>();
        parsed.push_back(std::move(e));
      }
      if (!parsed.empty()) out = std::move(parsed);
    };
    if (auto wi = raw.find("workIns"); wi != raw.end()) parseEntries(*wi, dst.workIns);
    if (auto tk = raw.find("talks"); tk != raw.end()) parseEntries(*tk, dst.talks);
    if (auto cb = raw.find("classroomBubbles"); cb != raw.end() && cb->is_object()) {
      for (auto it = cb->begin(); it != cb->end(); ++it) {
        if (it.key().empty() || !it.value().is_object()) continue;
        ClassroomBubbleOffset off{};
        sanitizeSide(it.value(), "side", off.side);
        readNum(it.value(), "x", off.x);
        readNum(it.value(), "y", off.y);
        const std::string baseKey = fs::path(it.key()).filename().string();
        dst.classroomBubbles[baseKey] = off;
        const std::string lowKey = ToLowerAscii(baseKey);
        if (lowKey != baseKey) dst.classroomBubbles[lowKey] = std::move(off);
      }
    }
  };

  std::error_code ec;
  if (!devtoolsJsonPath.empty() && fs::is_regular_file(devtoolsJsonPath, ec) && !ec) {
    try {
      std::ifstream ifs(devtoolsJsonPath, std::ios::binary);
      const nlohmann::json root = nlohmann::json::parse(ifs);
      if (root.is_object()) {
        if (auto it = root.find("arona"); it != root.end()) mergeTheme(m_aronaFraming, *it);
        if (auto it = root.find("plana"); it != root.end()) mergeTheme(m_planaFraming, *it);
        m_hasDevToolsOverrides = true;
      }
    } catch (...) {
    }
  }

  m_framing = m_isPlana ? m_planaFraming : m_aronaFraming;
  ComputeCamera(0.0f);
  if (m_closeup.skeleton) ComputeCloseUpCamera();
  return m_hasDevToolsOverrides;
}

bool ClassroomSceneD3D11::SaveDevToolsConfig(const fs::path& devtoolsJsonPath) const {
  if (devtoolsJsonPath.empty()) return false;
  nlohmann::json root = nlohmann::json::object();
  std::error_code ec;
  if (fs::is_regular_file(devtoolsJsonPath, ec) && !ec) {
    try {
      std::ifstream ifs(devtoolsJsonPath, std::ios::binary);
      nlohmann::json parsed = nlohmann::json::parse(ifs);
      if (parsed.is_object()) root = std::move(parsed);
    } catch (...) {
    }
  }

  auto dumpEntries = [](const std::vector<ClassroomVoiceEntry>& items) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& e : items) {
      nlohmann::json o = {
          {"voice", e.voice},
          {"expression", e.expression},
          {"text", e.text},
      };
      if (!e.voiceNext.empty()) o["voiceNext"] = e.voiceNext;
      if (!e.group.empty()) o["group"] = e.group;
      arr.push_back(std::move(o));
    }
    return arr;
  };
  auto dumpTheme = [&](const ClassroomFramingConfig& c) {
    nlohmann::json cb = nlohmann::json::object();
    for (const auto& [k, v] : c.classroomBubbles) {
      cb[k] = {{"side", v.side}, {"x", v.x}, {"y", v.y}};
    }
    return nlohmann::json{
        {"stage",
         {{"idle", c.stageIdle},
          {"zoom", c.stageZoom},
          {"offsetX", c.stageOffsetX},
          {"offsetY", c.stageOffsetY},
          {"timeScale", c.stageTimeScale},
          {"targetFps", c.stageTargetFps},
          {"holoDurationMs", c.holoDurationMs},
          {"holoGlow", c.holoGlow},
          {"bubbleSide", c.stageBubbleSide},
          {"bubbleX", c.stageBubbleX},
          {"bubbleY", c.stageBubbleY}}},
        {"closeup",
         {{"scale", c.closeupScale},
          {"offsetX", c.closeupOffsetX},
          {"offsetY", c.closeupOffsetY},
          {"eyeStrength", c.closeupEyeStrength},
          {"patStrength", c.closeupPatStrength},
          {"bubbleX", c.closeupBubbleX},
          {"bubbleY", c.closeupBubbleY},
          {"showBubble", c.closeupShowBubble}}},
        {"hitboxes",
         {{"show", c.hitboxesShow},
          {"pat", {{"x", c.patX}, {"y", c.patY}, {"w", c.patW}, {"h", c.patH}}},
          {"talk", {{"x", c.talkX}, {"y", c.talkY}, {"w", c.talkW}, {"h", c.talkH}}}}},
        {"voice", {{"volume", c.voiceVolume}, {"muted", c.voiceMuted}}},
        {"workIns", dumpEntries(c.workIns)},
        {"talks", dumpEntries(c.talks)},
        {"classroomBubbles", std::move(cb)},
    };
  };

  root["arona"] = dumpTheme(m_aronaFraming);
  root["plana"] = dumpTheme(m_planaFraming);
  try {
    if (!devtoolsJsonPath.parent_path().empty()) {
      fs::create_directories(devtoolsJsonPath.parent_path(), ec);
    }
    std::ofstream ofs(devtoolsJsonPath, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs << root.dump(2) << "\n";
    return ofs.good();
  } catch (...) {
    return false;
  }
}

bool ClassroomSceneD3D11::Init(ID3D11Device* device,
                               const fs::path& shittimAssetsDir,
                               const fs::path& spineShaderPath) {
  Shutdown();
  if (!device) return false;
  m_device = device;
  m_assetsDir = shittimAssetsDir;
  m_textureLoader = std::make_unique<D3D11TextureLoader>(device);
  if (!m_renderer.init(device, spineShaderPath)) {
    Shutdown();
    return false;
  }
  InitHoloPipeline();
  return true;
}

void ClassroomSceneD3D11::Shutdown() {
  UnloadTheme();
  ShutdownHoloPipeline();
  m_renderer.shutdown();
  m_textureLoader.reset();
  m_device = nullptr;
}

bool ClassroomSceneD3D11::InitHoloPipeline() {
  ShutdownHoloPipeline();
  if (!m_device) return false;

  auto compile = [](const char* entry, const char* target,
                    Microsoft::WRL::ComPtr<ID3DBlob>& out) {
    Microsoft::WRL::ComPtr<ID3DBlob> err;
    return SUCCEEDED(D3DCompile(kHoloHlsl, std::strlen(kHoloHlsl), "ClassroomHolo", nullptr,
                                nullptr, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL2, 0, &out,
                                &err));
  };

  Microsoft::WRL::ComPtr<ID3DBlob> cVs, cPs, tVs, tPs;
  if (!compile("VSHoloComp", "vs_5_0", cVs) || !compile("PSHoloComp", "ps_5_0", cPs) ||
      !compile("VSHoloTri", "vs_5_0", tVs) || !compile("PSHoloTri", "ps_5_0", tPs)) {
    return false;
  }

  if (FAILED(m_device->CreateVertexShader(cVs->GetBufferPointer(), cVs->GetBufferSize(), nullptr,
                                          &m_holoCompVs)) ||
      FAILED(m_device->CreatePixelShader(cPs->GetBufferPointer(), cPs->GetBufferSize(), nullptr,
                                         &m_holoCompPs)) ||
      FAILED(m_device->CreateVertexShader(tVs->GetBufferPointer(), tVs->GetBufferSize(), nullptr,
                                          &m_holoTriVs)) ||
      FAILED(m_device->CreatePixelShader(tPs->GetBufferPointer(), tPs->GetBufferSize(), nullptr,
                                         &m_holoTriPs))) {
    ShutdownHoloPipeline();
    return false;
  }

  constexpr D3D11_INPUT_ELEMENT_DESC kTriLayout[] = {
      {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
      {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
      {"TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
      {"TEXCOORD", 2, DXGI_FORMAT_R32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
  };
  if (FAILED(m_device->CreateInputLayout(kTriLayout, static_cast<UINT>(std::size(kTriLayout)),
                                         tVs->GetBufferPointer(), tVs->GetBufferSize(),
                                         &m_holoTriLayout))) {
    ShutdownHoloPipeline();
    return false;
  }

  auto makeDynBuf = [&](UINT bytes, UINT bindFlags, Microsoft::WRL::ComPtr<ID3D11Buffer>& out) {
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = bytes;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = bindFlags;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return SUCCEEDED(m_device->CreateBuffer(&bd, nullptr, &out));
  };
  if (!makeDynBuf(sizeof(HoloCompCB), D3D11_BIND_CONSTANT_BUFFER, m_holoCompCb) ||
      !makeDynBuf(sizeof(HoloTriCB), D3D11_BIND_CONSTANT_BUFFER, m_holoTriCb) ||
      !makeDynBuf(static_cast<UINT>(sizeof(HoloTriVert) * kMaxHoloTriCount * 6),
                  D3D11_BIND_VERTEX_BUFFER, m_holoTriVb)) {
    ShutdownHoloPipeline();
    return false;
  }

  D3D11_SAMPLER_DESC sd{};
  sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
  sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
  sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
  sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
  D3D11_RASTERIZER_DESC rd{};
  rd.FillMode = D3D11_FILL_SOLID;
  rd.CullMode = D3D11_CULL_NONE;
  D3D11_DEPTH_STENCIL_DESC dsd{};
  dsd.DepthEnable = FALSE;
  D3D11_BLEND_DESC bPma{};
  bPma.RenderTarget[0].BlendEnable = TRUE;
  bPma.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
  bPma.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
  bPma.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
  bPma.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
  bPma.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
  bPma.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
  bPma.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
  D3D11_BLEND_DESC bAdd{};
  bAdd.RenderTarget[0].BlendEnable = TRUE;
  bAdd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
  bAdd.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
  bAdd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
  bAdd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
  bAdd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
  bAdd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
  bAdd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

  if (FAILED(m_device->CreateSamplerState(&sd, &m_holoSampler)) ||
      FAILED(m_device->CreateRasterizerState(&rd, &m_holoRaster)) ||
      FAILED(m_device->CreateDepthStencilState(&dsd, &m_holoDepth)) ||
      FAILED(m_device->CreateBlendState(&bPma, &m_holoBlendPma)) ||
      FAILED(m_device->CreateBlendState(&bAdd, &m_holoBlendAdd))) {
    ShutdownHoloPipeline();
    return false;
  }
  return true;
}

void ClassroomSceneD3D11::ShutdownHoloPipeline() {
  ReleaseHoloTarget();
  m_holoBlendAdd.Reset();
  m_holoBlendPma.Reset();
  m_holoDepth.Reset();
  m_holoRaster.Reset();
  m_holoSampler.Reset();
  m_holoTriCb.Reset();
  m_holoTriVb.Reset();
  m_holoTriLayout.Reset();
  m_holoTriPs.Reset();
  m_holoTriVs.Reset();
  m_holoCompCb.Reset();
  m_holoCompPs.Reset();
  m_holoCompVs.Reset();
}

bool ClassroomSceneD3D11::EnsureHoloTarget() {
  if (!m_device || !m_holoCompPs || m_width == 0 || m_height == 0) return false;
  if (m_holoRtv && m_holoSrv && m_holoW == m_width && m_holoH == m_height) return true;
  ReleaseHoloTarget();
  D3D11_TEXTURE2D_DESC td{};
  td.Width = m_width;
  td.Height = m_height;
  td.MipLevels = 1;
  td.ArraySize = 1;
  td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  td.SampleDesc.Count = 1;
  td.Usage = D3D11_USAGE_DEFAULT;
  td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
  if (FAILED(m_device->CreateTexture2D(&td, nullptr, &m_holoTex)) ||
      FAILED(m_device->CreateRenderTargetView(m_holoTex.Get(), nullptr, &m_holoRtv)) ||
      FAILED(m_device->CreateShaderResourceView(m_holoTex.Get(), nullptr, &m_holoSrv))) {
    ReleaseHoloTarget();
    return false;
  }
  m_holoW = m_width;
  m_holoH = m_height;
  return true;
}

void ClassroomSceneD3D11::ReleaseHoloTarget() {
  m_holoSrv.Reset();
  m_holoRtv.Reset();
  m_holoTex.Reset();
  m_holoW = 0;
  m_holoH = 0;
}

void ClassroomSceneD3D11::CancelIdleVoiceScheduler() {
  m_idleSched = IdleSchedState::Off;
  m_activeSeq.clear();
  m_activeSeqIdx = 0;
  m_idleTimerSec = 0.0f;
  m_seqPlayElapsedSec = 0.0f;
  m_idleLoopCount = 0;
}

void ClassroomSceneD3D11::ScheduleClassroomIdleVoices() {
  CancelIdleVoiceScheduler();
  if (!m_room.skeleton || !m_room.state || m_closeMode != CloseUpMode::Idle) return;
  m_lastTrack1LoopIdx = 0;
  if (spine::TrackEntry* te = m_room.state->getCurrent(1)) {
    const float dur = te->getAnimation() ? te->getAnimation()->getDuration() : 0.0f;
    if (dur > 0.01f) m_lastTrack1LoopIdx = static_cast<int>(std::floor(te->getTrackTime() / dur));
  }
  StartIdleVoiceDelay(true);
}

void ClassroomSceneD3D11::StartIdleVoiceDelay(bool isFirst) {
  if (!m_room.skeleton || m_closeMode != CloseUpMode::Idle) return;
  const auto prof = ResolveIdleVoiceProfile(m_isPlana, m_idleAnim, m_companionAnim);
  const auto& pool = isFirst ? (!prof.inPool.empty() ? prof.inPool : prof.talkPool)
                             : (!prof.talkPool.empty() ? prof.talkPool : prof.inPool);
  if (pool.empty()) {
    m_idleSched = IdleSchedState::Off;
    return;
  }

  std::vector<size_t> cands;
  for (size_t i = 0; i < pool.size(); ++i) {
    if (pool.size() <= 1 || pool[i].empty() || pool[i][0] != m_lastIdleVoice) cands.push_back(i);
  }
  if (cands.empty()) cands.push_back(0);
  std::uniform_int_distribution<size_t> pickDist(0, cands.size() - 1);
  m_activeSeq = pool[cands[pickDist(m_rng)]];
  if (m_activeSeq.empty()) {
    m_idleSched = IdleSchedState::Off;
    return;
  }
  m_lastIdleVoice = m_activeSeq[0];

  // Append companion follow-up line after initial inPool voice (e.g. Arona Idle_00 + Plana Idle_11/12).
  if (isFirst && !prof.followUpPool.empty()) {
    std::uniform_int_distribution<size_t> fDist(0, prof.followUpPool.size() - 1);
    m_activeSeq.push_back(prof.followUpPool[fDist(m_rng)]);
  }
  m_activeSeqIdx = 0;

  float delaySec = 0.0f;
  if (isFirst) {
    if (m_activeSeq[0] == "arona_work_sleep_in_1.ogg") {
      delaySec = 2.0f;
    } else if (m_activeSeq[0] == "arona_work_sleep_in_2.ogg") {
      delaySec = 4.0f;
    } else {
      std::uniform_real_distribution<float> dDist(prof.inDelayMinSec, prof.inDelayMaxSec);
      delaySec = dDist(m_rng);
    }
    m_idleSched = IdleSchedState::WaitingInDelay;
  } else {
    delaySec = prof.talkDelaySec;
    m_idleSched = IdleSchedState::WaitingTalkDelay;
  }
  m_idleTimerSec = delaySec;
}

ClassroomTalkReaction ClassroomSceneD3D11::BuildClassroomVoiceReaction(
    const std::string& voiceFilename, bool isIdleChatter) const {
  ClassroomTalkReaction rx;
  rx.voiceFilename = voiceFilename;
  const bool isPlanaVoice = StartsWith(ToLowerAscii(voiceFilename), "np0035_");
  rx.speaker = isPlanaVoice ? "Plana" : "Arona";
  rx.durationSec = 3.2f;
  rx.isIdleChatter = isIdleChatter;

  const auto& subs = ClassroomSubtitlesMap();
  if (auto it = subs.find(voiceFilename); it != subs.end()) {
    rx.subtitle = it->second;
  }
  const fs::path cand =
      m_assetsDir / L"voice" / (isPlanaVoice ? L"plana" : L"arona") / fs::path(voiceFilename);
  std::error_code ec;
  if (fs::is_regular_file(cand, ec)) {
    rx.voiceFile = cand;
  }
  return rx;
}

void ClassroomSceneD3D11::UpdateIdleVoiceScheduler(float dtSec) {
  if (m_closeMode != CloseUpMode::Idle || m_idleSched == IdleSchedState::Off || !m_room.state) {
    return;
  }

  // Track completions of Track 1 (m_idleAnim) for periodic talkPool chatter.
  if (spine::TrackEntry* te = m_room.state->getCurrent(1)) {
    const float dur = te->getAnimation() ? te->getAnimation()->getDuration() : 0.0f;
    if (dur > 0.01f) {
      const int curLoopIdx = static_cast<int>(std::floor(te->getTrackTime() / dur));
      if (curLoopIdx > m_lastTrack1LoopIdx) {
        const int completed = curLoopIdx - m_lastTrack1LoopIdx;
        m_lastTrack1LoopIdx = curLoopIdx;
        if (m_idleSched == IdleSchedState::WaitingLoops && !m_voiceSpeaking) {
          m_idleLoopCount += completed;
          if (m_idleLoopCount >= m_idleTargetLoops) {
            StartIdleVoiceDelay(false);
          }
        }
      }
    }
  }

  if (m_idleSched == IdleSchedState::WaitingInDelay ||
      m_idleSched == IdleSchedState::WaitingTalkDelay) {
    m_idleTimerSec -= dtSec;
    if (m_idleTimerSec <= 0.0f && !m_voiceSpeaking && !m_pendingReaction.has_value()) {
      m_pendingReaction = BuildClassroomVoiceReaction(m_activeSeq[m_activeSeqIdx], true);
      m_idleSched = IdleSchedState::PlayingSequence;
      m_seqPlayElapsedSec = 0.0f;
    }
  } else if (m_idleSched == IdleSchedState::PlayingSequence) {
    m_seqPlayElapsedSec += dtSec;
    // Wait until host picks up & finishes the active voice line (or 0.25s grace if muted/missing).
    if (!m_pendingReaction.has_value() && !m_voiceSpeaking && m_seqPlayElapsedSec >= 0.25f) {
      if (m_activeSeqIdx + 1 < m_activeSeq.size()) {
        ++m_activeSeqIdx;
        m_idleSched = IdleSchedState::WaitingSeqGap;
        m_idleTimerSec = 0.350f;  // exact seqGapMs = 350ms
      } else {
        const auto prof = ResolveIdleVoiceProfile(m_isPlana, m_idleAnim, m_companionAnim);
        std::uniform_int_distribution<int> loopDist(prof.loopMin, prof.loopMax);
        m_idleTargetLoops = loopDist(m_rng);
        m_idleLoopCount = 0;
        m_idleSched = IdleSchedState::WaitingLoops;
      }
    }
  } else if (m_idleSched == IdleSchedState::WaitingSeqGap) {
    m_idleTimerSec -= dtSec;
    if (m_idleTimerSec <= 0.0f && !m_voiceSpeaking && !m_pendingReaction.has_value()) {
      m_pendingReaction = BuildClassroomVoiceReaction(m_activeSeq[m_activeSeqIdx], true);
      m_idleSched = IdleSchedState::PlayingSequence;
      m_seqPlayElapsedSec = 0.0f;
    }
  }
}

void ClassroomSceneD3D11::ResetCloseUp() {
  const bool wasInCloseUp = (m_closeMode != CloseUpMode::Idle);
  const bool wasReturnMat = (m_closeMode == CloseUpMode::ReturnMat);
  m_closeMode = CloseUpMode::Idle;
  m_closeAlpha = 0.0f;
  m_seatedAlpha = 1.0f;
  m_seatedHoloMix = 0.0f;
  m_seatedHoloGlow = 0.0f;
  m_holoMix = 0.0f;
  m_holoGlow = 0.0f;
  m_bubbleOpacity = 1.0f;
  m_voiceSpeaking = false;
  m_workInPending = false;
  m_pendingHideBubble = false;
  m_pendingReaction.reset();
  m_closeSeq.clear();
  m_closeSeqIdx = 0;
  m_closeSeqElapsedSec = 0.0f;
  m_closePtrMode = ClosePointerMode::None;
  m_pendingHoldSec = 0.0f;
  m_activeExpr.clear();
  m_exprBlinkResetActive = false;
  m_lipMorph = 0.0f;
  m_lipActiveBlend = 0.0f;
  m_lipFast = 0.0f;
  m_lipSlow = 0.0f;
  m_lipOpenEma = 0.0f;
  m_lipExternalTimeSec = -1.0f;
  m_lipEnvelope.clear();
  ReleaseHoloTarget();

  if (m_room.state && m_room.skeletonData && !m_idleAnim.empty()) {
    if (!wasReturnMat) {
      ApplyRoomIdlePose();
    }
    if (wasInCloseUp) {
      ScheduleClassroomIdleVoices();
    }
  }
}

void ClassroomSceneD3D11::ReleaseCloseUpResources() {
  m_closeup = {};
  m_touchEyeBone = nullptr;
  m_touchPointBone = nullptr;
  m_lipMouthBone = nullptr;
  m_lipMouthSlots.clear();
  m_lipClosed = {};
  m_lipOpen = {};
  m_lipSyncReady = false;
  m_hasCloseScreenRect = false;
}

void ClassroomSceneD3D11::UnloadCloseUp() {
  ResetCloseUp();
  ReleaseCloseUpResources();
}

void ClassroomSceneD3D11::UnloadTheme() {
  CancelIdleVoiceScheduler();
  UnloadCloseUp();
  m_room = {};
  m_idleAnim.clear();
  m_companionAnim.clear();
  m_touchMAnim.clear();
  m_touchAAnim.clear();
  m_compTouchMAnim.clear();
  m_compTouchAAnim.clear();
  m_bgSlotNames.clear();
  m_companionSlotNames.clear();
  m_themeLoaded = false;
}

bool ClassroomSceneD3D11::LoadSkeleton(const fs::path& skelPath,
                                       const fs::path& atlasPath,
                                       SpineInstance& out,
                                       float defaultMix) {
  std::error_code ec;
  if (!fs::is_regular_file(skelPath, ec) || !fs::is_regular_file(atlasPath, ec)) {
    return false;
  }

  std::ifstream atlasIn(atlasPath, std::ios::binary);
  if (!atlasIn) return false;
  const std::string atlasText((std::istreambuf_iterator<char>(atlasIn)),
                              std::istreambuf_iterator<char>());
  const bool isPma = atlasText.find("pma:true") != std::string::npos ||
                     atlasText.find("pma: true") != std::string::npos;

  auto atlas = std::make_unique<spine::Atlas>(PathToUtf8(atlasPath).c_str(), m_textureLoader.get());
  if (atlas->getPages().size() == 0) return false;

  std::ifstream skelIn(skelPath, std::ios::binary);
  if (!skelIn) return false;
  std::vector<unsigned char> skelBytes((std::istreambuf_iterator<char>(skelIn)),
                                       std::istreambuf_iterator<char>());
  if (skelBytes.empty()) return false;

  spine::SkeletonBinary binary(atlas.get());
  binary.setScale(1.0f);
  std::unique_ptr<spine::SkeletonData> skelData(
      binary.readSkeletonData(skelBytes.data(), static_cast<int>(skelBytes.size())));
  if (!skelData) return false;

  auto skeleton = std::make_unique<spine::Skeleton>(skelData.get());
  auto stateData = std::make_unique<spine::AnimationStateData>(skelData.get());
  stateData->setDefaultMix(defaultMix);
  auto state = std::make_unique<spine::AnimationState>(stateData.get());

  skeleton->setToSetupPose();
  skeleton->updateWorldTransform(spine::Physics_Reset);

  out.atlas = std::move(atlas);
  out.skeletonData = std::move(skelData);
  out.skeleton = std::move(skeleton);
  out.stateData = std::move(stateData);
  out.state = std::move(state);
  out.isPma = isPma;
  return true;
}

std::string ClassroomSceneD3D11::PickIdleForTheme(bool isPlana, spine::SkeletonData& skelData) {
  const auto& themeCfg = isPlana ? m_planaFraming : m_aronaFraming;
  if (!themeCfg.stageIdle.empty() && themeCfg.stageIdle != "random" &&
      skelData.findAnimation(themeCfg.stageIdle.c_str())) {
    (isPlana ? m_lastIdlePlana : m_lastIdleArona) = themeCfg.stageIdle;
    return themeCfg.stageIdle;
  }

  std::vector<std::string> available;
  if (isPlana) {
    for (const char* name : kPlanaIdles) {
      if (skelData.findAnimation(name)) available.emplace_back(name);
    }
  } else {
    for (const char* name : kAronaIdles) {
      if (skelData.findAnimation(name)) available.emplace_back(name);
    }
  }

  if (available.empty()) {
    static const std::regex kIdleDigitsRe(R"(^Idle_\d+$)", std::regex_constants::icase);
    auto& anims = skelData.getAnimations();
    for (size_t i = 0; i < anims.size(); ++i) {
      const std::string nm = anims[i]->getName().buffer();
      if (std::regex_match(nm, kIdleDigitsRe)) return nm;
    }
    return anims.size() > 0 ? std::string(anims[0]->getName().buffer()) : std::string{};
  }

  std::string& prev = isPlana ? m_lastIdlePlana : m_lastIdleArona;
  std::vector<std::string> pool;
  for (const auto& nm : available) {
    if (available.size() <= 1 || nm != prev) pool.push_back(nm);
  }
  if (pool.empty()) pool = available;
  std::uniform_int_distribution<size_t> dist(0, pool.size() - 1);
  const std::string chosen = pool[dist(m_rng)];
  prev = chosen;
  return chosen;
}

void ClassroomSceneD3D11::RollCompanionIdle(bool isPlana,
                                            spine::SkeletonData& skelData,
                                            const std::string& baseIdle) {
  m_companionAnim.clear();
  m_companionSlotNames.clear();
  m_compTouchAAnim.clear();
  m_compTouchMAnim.clear();

  std::uniform_real_distribution<float> rollDist(0.0f, 1.0f);
  const float r = rollDist(m_rng);

  if (!isPlana && baseIdle == "Idle_00") {
    if (r < 0.30f && skelData.findAnimation("Idle_12")) {
      m_companionAnim = "Idle_12";
    } else if (r < 0.60f && skelData.findAnimation("Idle_11")) {
      m_companionAnim = "Idle_11";
    }
  } else if (isPlana && baseIdle == "Idle_01") {
    if (r < 0.50f && skelData.findAnimation("Idle_11")) {
      m_companionAnim = "Idle_11";
    }
  }
  if (m_companionAnim.empty()) return;

  if (skelData.findAnimation((m_companionAnim + "_Touch_A").c_str())) {
    m_compTouchAAnim = m_companionAnim + "_Touch_A";
  }
  if (skelData.findAnimation((m_companionAnim + "_Touch_M").c_str())) {
    m_compTouchMAnim = m_companionAnim + "_Touch_M";
  }

  // Extract companionSlotNames by sampling baseIdle across 6 steps and diffing against compAnim.
  spine::Skeleton probe(&skelData);
  spine::AnimationStateData probeSd(&skelData);
  spine::AnimationState probeSt(&probeSd);
  std::unordered_set<std::string> baseVisible;

  probe.setToSetupPose();
  PlayAnimationIfExists(&probeSt, &skelData, 0, "Idle_background_00", true);
  PlayAnimationIfExists(&probeSt, &skelData, 1, baseIdle, true);
  for (int step = 0; step < 6; ++step) {
    probeSt.update(0.2f);
    probeSt.apply(probe);
    auto& slots = probe.getSlots();
    for (size_t i = 0; i < slots.size(); ++i) {
      if (slots[i] && slots[i]->getAttachment() && slots[i]->getColor().a > 0.01f) {
        baseVisible.insert(slots[i]->getData().getName().buffer());
      }
    }
  }

  probe.setToSetupPose();
  probeSt.clearTracks();
  PlayAnimationIfExists(&probeSt, &skelData, 4, m_companionAnim, true);
  for (int step = 0; step < 6; ++step) {
    probeSt.update(0.2f);
    probeSt.apply(probe);
    auto& slots = probe.getSlots();
    for (size_t i = 0; i < slots.size(); ++i) {
      if (!slots[i] || !slots[i]->getAttachment() || slots[i]->getColor().a <= 0.01f) continue;
      const std::string nm = slots[i]->getData().getName().buffer();
      if (!baseVisible.contains(nm) && !m_bgSlotNames.contains(nm)) {
        m_companionSlotNames.insert(nm);
      }
    }
  }
}

void ClassroomSceneD3D11::ResolveTouchAnims(spine::SkeletonData& skelData,
                                            const std::string& idleAnim) {
  m_touchAAnim.clear();
  m_touchMAnim.clear();
  if (idleAnim.empty()) return;

  const std::string aName = idleAnim + "_Touch_A";
  if (skelData.findAnimation(aName.c_str())) {
    m_touchAAnim = aName;
  } else if (idleAnim == "Idle_04" && skelData.findAnimation("Idle_04_Touch_Add")) {
    m_touchAAnim = "Idle_04_Touch_Add";
  }

  const std::string mName = idleAnim + "_Touch_M";
  if (skelData.findAnimation(mName.c_str())) {
    m_touchMAnim = mName;
  }
}

void ClassroomSceneD3D11::ComputeCharFocus(spine::SkeletonData& skelData,
                                           const std::string& chosenIdle) {
  m_bgSlotNames.clear();
  m_charAnchorAll = {};
  m_charAnchorArona = {};
  m_charAnchorPlana = {};
  m_hasDuoAnchors = false;

  spine::Skeleton probe(&skelData);
  spine::AnimationStateData probeStateData(&skelData);
  spine::AnimationState probeState(&probeStateData);

  // Pass 1: Identify background & furniture slots active during Idle_background_00 at t = 0.1s.
  probe.setToSetupPose();
  if (PlayAnimationIfExists(&probeState, &skelData, 0, "Idle_background_00", true)) {
    probeState.update(0.1f);
    probeState.apply(probe);
    auto& slots = probe.getSlots();
    for (size_t i = 0; i < slots.size(); ++i) {
      spine::Slot* s = slots[i];
      if (!s) continue;
      const std::string nm = s->getData().getName().buffer();
      if (IsFurnitureSlotName(nm) || (s->getAttachment() && s->getColor().a > 0.01f)) {
        m_bgSlotNames.insert(nm);
      }
    }
  }

  // Pass 2: Compute solo & duo (grp00/grp01 + coat heuristic) character anchors (StudioUiHtml.h:L4933-L5015).
  probe.setToSetupPose();
  probeState.clearTracks();
  PlayAnimationIfExists(&probeState, &skelData, 0, "Idle_background_00", true);
  PlayAnimationIfExists(&probeState, &skelData, 1, chosenIdle, true);
  probeState.update(0.1f);
  probeState.apply(probe);
  probe.updateWorldTransform(spine::Physics_Reset);

  struct AccBox {
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    int hits = 0;
    bool hasCoat = false;
    void add(float vx, float vy) {
      minX = std::min(minX, vx);
      maxX = std::max(maxX, vx);
      minY = std::min(minY, vy);
      maxY = std::max(maxY, vy);
    }
    CharAnchor toAnchor() const {
      const float cx = (minX + maxX) * 0.5f;
      const float h = maxY - minY;
      const float halfW = std::min((maxX - minX) * 0.28f, 68.0f);
      return {cx, (minY + maxY) * 0.5f, cx - halfW, cx + halfW, minY + h * 0.55f};
    }
  };

  AccBox allBox, grp00, grp01, nightArona, nightPlana;
  static const std::regex kGrp00Re(R"(^[A-Za-z]_00(?:$|[^0-9]))", std::regex_constants::icase);
  static const std::regex kGrp01Re(R"(^[A-Za-z]_01(?:$|[^0-9]))", std::regex_constants::icase);

  std::vector<float> verts;
  auto& slots = probe.getSlots();
  for (size_t i = 0; i < slots.size(); ++i) {
    spine::Slot* s = slots[i];
    if (!s || s->getColor().a <= 0.01f) continue;
    spine::Attachment* att = s->getAttachment();
    if (!att) continue;
    const std::string sName = s->getData().getName().buffer();
    if (m_bgSlotNames.contains(sName)) continue;

    const std::string bName = ToLowerAscii(s->getBone().getData().getName().buffer());
    if (bName == "root" || bName.find("shadow") != std::string::npos) continue;

    const std::string aName = att->getName().buffer();
    const std::string combinedLow = ToLowerAscii(sName + " " + aName);
    AccBox* grp = std::regex_search(aName, kGrp01Re)
                      ? &grp01
                      : (std::regex_search(aName, kGrp00Re) ? &grp00 : nullptr);
    if (grp && combinedLow.find("coat") != std::string::npos) grp->hasCoat = true;
    AccBox* nightGrp = m_isPlana
                           ? (IsPlanaNighttimeAronaSlot(sName) ? &nightArona : &nightPlana)
                           : nullptr;

    if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
      auto* mesh = static_cast<spine::MeshAttachment*>(att);
      const size_t len = mesh->getWorldVerticesLength();
      if (len < 6) continue;
      verts.resize(len);
      mesh->computeWorldVertices(*s, 0, len, verts.data(), 0, 2);
      for (size_t v = 0; v < len; v += 2) {
        allBox.add(verts[v], verts[v + 1]);
        if (grp) grp->add(verts[v], verts[v + 1]);
        if (nightGrp) nightGrp->add(verts[v], verts[v + 1]);
      }
      ++allBox.hits;
      if (grp) ++grp->hits;
      if (nightGrp) ++nightGrp->hits;
    } else if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
      auto* reg = static_cast<spine::RegionAttachment*>(att);
      verts.resize(8);
      reg->computeWorldVertices(*s, verts.data(), 0, 2);
      for (size_t v = 0; v < 8; v += 2) {
        allBox.add(verts[v], verts[v + 1]);
        if (grp) grp->add(verts[v], verts[v + 1]);
        if (nightGrp) nightGrp->add(verts[v], verts[v + 1]);
      }
      ++allBox.hits;
      if (grp) ++grp->hits;
      if (nightGrp) ++nightGrp->hits;
    }
  }

  if (allBox.hits > 0 && allBox.maxX > allBox.minX && allBox.maxY > allBox.minY) {
    m_charAnchorAll = allBox.toAnchor();
    if (m_isPlana && nightArona.hits >= 3 && nightPlana.hits >= 3) {
      const CharAnchor aArona = nightArona.toAnchor();
      const CharAnchor aPlana = nightPlana.toAnchor();
      if (std::abs(aArona.x - aPlana.x) > 40.0f) {
        m_charAnchorArona = aArona;
        m_charAnchorPlana = aPlana;
        m_hasDuoAnchors = true;
      }
    }
    if (!m_hasDuoAnchors && grp00.hits >= 3 && grp01.hits >= 3) {
      const CharAnchor a0 = grp00.toAnchor();
      const CharAnchor a1 = grp01.toAnchor();
      if (std::abs(a0.x - a1.x) > 40.0f) {
        if (grp01.hasCoat && !grp00.hasCoat) {
          m_charAnchorPlana = a1;
          m_charAnchorArona = a0;
        } else {
          m_charAnchorPlana = a0;
          m_charAnchorArona = a1;
        }
        m_hasDuoAnchors = true;
      }
    }
  }
}

void ClassroomSceneD3D11::ApplyRoomIdlePose() {
  if (!m_room.skeleton || !m_room.skeletonData || !m_room.state) return;
  float prevBgTime = 0.0f;
  if (spine::TrackEntry* curBg = m_room.state->getCurrent(0)) {
    if (curBg->getAnimation() && curBg->getAnimation()->getName() == "Idle_background_00") {
      prevBgTime = curBg->getTrackTime();
    }
  }
  m_room.state->clearTracks();
  m_room.skeleton->setToSetupPose();
  if (spine::TrackEntry* bg = PlayAnimationIfExists(
          m_room.state.get(), m_room.skeletonData.get(), 0, "Idle_background_00", true)) {
    bg->setMixDuration(0.0f);
    if (std::isfinite(prevBgTime) && prevBgTime > 0.0f) {
      const float dur = bg->getAnimation() ? bg->getAnimation()->getDuration() : 0.0f;
      if (dur > 0.0f) {
        prevBgTime = std::fmod(prevBgTime, dur);
        if (prevBgTime < 0.0f) prevBgTime += dur;
      }
      bg->setTrackTime(prevBgTime);
    }
  }
  if (!m_idleAnim.empty()) {
    if (spine::TrackEntry* idle = PlayAnimationIfExists(
            m_room.state.get(), m_room.skeletonData.get(), 1, m_idleAnim, true)) {
      idle->setMixDuration(0.0f);
    }
  }
  if (!m_companionAnim.empty()) {
    const bool validCompanion =
        (!m_isPlana && m_idleAnim == "Idle_00" &&
         (m_companionAnim == "Idle_11" || m_companionAnim == "Idle_12")) ||
        (m_isPlana && m_idleAnim == "Idle_01" && m_companionAnim == "Idle_11");
    if (validCompanion) {
      if (spine::TrackEntry* comp = PlayAnimationIfExists(
              m_room.state.get(), m_room.skeletonData.get(), 4, m_companionAnim, true)) {
        comp->setMixDuration(0.0f);
      }
    }
  }
  m_room.state->apply(*m_room.skeleton);
  m_room.skeleton->updateWorldTransform(spine::Physics_Reset);
}

bool ClassroomSceneD3D11::LoadTheme(bool isPlana) {
  if (!m_device || !m_textureLoader) return false;

  // Spec Section 3.2: Theme switch ALWAYS disposes Close-Up and stays in Classroom (Idle).
  UnloadTheme();
  m_isPlana = isPlana;
  m_framing = isPlana ? m_planaFraming : m_aronaFraming;

  const fs::path roomBase =
      m_assetsDir / (isPlana ? L"arona_workpage_nighttime_2" : L"arona_workpage_daytime_2");

  if (LoadSkeleton(roomBase.wstring() + L".skel", roomBase.wstring() + L".atlas", m_room, 0.0f)) {
    m_idleAnim = PickIdleForTheme(isPlana, *m_room.skeletonData);
    ResolveTouchAnims(*m_room.skeletonData, m_idleAnim);
    ComputeCharFocus(*m_room.skeletonData, m_idleAnim);
    RollCompanionIdle(isPlana, *m_room.skeletonData, m_idleAnim);

    ApplyRoomIdlePose();
    ScheduleClassroomIdleVoices();
  }

  m_themeLoaded = true;
  ComputeCamera(0.0f);
  return IsLoaded();
}

void ClassroomSceneD3D11::Resize(uint32_t width, uint32_t height) {
  m_width = std::max(1u, width);
  m_height = std::max(1u, height);
  if (m_holoW != m_width || m_holoH != m_height) {
    ReleaseHoloTarget();
  }
  ComputeCamera(0.0f);
  if (m_closeup.skeleton) ComputeCloseUpCamera();
}

void ClassroomSceneD3D11::SetStageCenterNorm(float normX) {
  m_targetAnchorX = std::clamp(normX, 0.14f, 0.55f);
}

void ClassroomSceneD3D11::SetFramingConfig(const ClassroomFramingConfig& cfg) {
  m_framing = cfg;
  (m_isPlana ? m_planaFraming : m_aronaFraming) = cfg;
  ComputeCamera(0.0f);
  if (m_closeup.skeleton) ComputeCloseUpCamera();
}

void ClassroomSceneD3D11::ResetThemeFramingToDefault(bool isPlana) {
  ClassroomFramingConfig def = MakeDefaultFramingConfig(isPlana);
  (isPlana ? m_planaFraming : m_aronaFraming) = def;
  if (m_isPlana == isPlana) {
    m_framing = def;
    ComputeCamera(0.0f);
    if (m_closeup.skeleton) ComputeCloseUpCamera();
  }
}

void ClassroomSceneD3D11::ApplyClassroomIdle(const std::string& idleName) {
  m_framing.stageIdle = idleName.empty() ? "random" : idleName;
  (m_isPlana ? m_planaFraming : m_aronaFraming).stageIdle = m_framing.stageIdle;
  if (!m_room.skeleton || !m_room.skeletonData || !m_room.state) return;

  m_idleAnim = PickIdleForTheme(m_isPlana, *m_room.skeletonData);
  ResolveTouchAnims(*m_room.skeletonData, m_idleAnim);
  ComputeCharFocus(*m_room.skeletonData, m_idleAnim);
  RollCompanionIdle(m_isPlana, *m_room.skeletonData, m_idleAnim);

  if (m_closeMode == CloseUpMode::Idle) {
    ApplyRoomIdlePose();
    ScheduleClassroomIdleVoices();
  }
}

ClassroomTalkReaction ClassroomSceneD3D11::ReplayTransition() {
  if (m_closeMode != CloseUpMode::Idle) {
    ResetCloseUp();
  }
  return TriggerCloseUp();
}

bool ClassroomSceneD3D11::HasCloseAnim(const std::string& baseName) const {
  if (!m_closeup.skeletonData || baseName.empty()) return false;
  return m_closeup.skeletonData->findAnimation(baseName.c_str()) != nullptr ||
         m_closeup.skeletonData->findAnimation((baseName + "_A").c_str()) != nullptr ||
         m_closeup.skeletonData->findAnimation((baseName + "_M").c_str()) != nullptr;
}

void ClassroomSceneD3D11::TriggerCloseTestAnim(const std::string& baseName) {
  if (!m_closeup.state || !m_closeup.skeletonData || m_closeMode != CloseUpMode::Active) return;
  if (baseName == "Idle_01") {
    m_closeup.state->clearTrack(1);
    m_closeup.state->clearTrack(2);
    PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 0, "Idle_01", true);
    return;
  }
  if (baseName == "Eye_Close_01") {
    if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 4,
                              "Eye_Close_01", false)) {
      m_closeup.state->addEmptyAnimation(4, 0.12f, 0.0f);
    }
    return;
  }
  if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 1,
                            baseName + "_A", false)) {
    m_closeup.state->addEmptyAnimation(1, 0.20f, 0.0f);
  }
  if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 2,
                            baseName + "_M", false)) {
    m_closeup.state->addEmptyAnimation(2, 0.20f, 0.0f);
  }
}

ClassroomTalkReaction ClassroomSceneD3D11::PreviewCustomTalk(const ClassroomVoiceEntry& entry) {
  const fs::path voiceDir = m_assetsDir / L"voice" / (m_isPlana ? L"plana" : L"arona");
  std::error_code ec;
  ClassroomTalkReaction rx;
  rx.speaker = m_isPlana ? "Plana" : "Arona";
  rx.subtitle = entry.text;
  rx.expression = entry.expression;
  rx.durationSec = 3.4f;
  rx.isCloseUpTalk = IsCloseUpActive();
  rx.clearExprAfter = !entry.expression.empty();
  if (!entry.voice.empty()) {
    rx.voiceFilename = entry.voice;
    const fs::path cand = voiceDir / fs::path(entry.voice);
    if (fs::is_regular_file(cand, ec)) rx.voiceFile = cand;
  }
  if (IsCloseUpActive() && !entry.expression.empty()) {
    SetExpression(entry.expression);
  }
  return rx;
}

ClassroomTalkReaction ClassroomSceneD3D11::PreviewClassroomVoice(
    const std::string& voiceFilename) const {
  return BuildClassroomVoiceReaction(voiceFilename, false);
}

void ClassroomSceneD3D11::SetPointer(float clientX, float clientY, bool active) {
  m_pointerActive = active;
  m_ptrCurX = clientX;
  m_ptrCurY = clientY;
  if (!active || m_width == 0 || m_height == 0) {
    m_pointerNormX = 0.0f;
    m_pointerNormY = 0.0f;
    return;
  }
  // Exact StudioUiHtml.h:L5285-L5290 pointer normalization (right = +X, up = +Y in Spine world).
  const float w = static_cast<float>(m_width);
  const float h = static_cast<float>(m_height);
  const float cx = m_hasCloseScreenRect ? (m_closeScreenX0 + m_closeScreenX1) * 0.5f
                                        : (w * m_curAnchorX);
  const float cy = m_hasCloseScreenRect
                       ? (m_closeScreenY0 + (m_closeScreenY1 - m_closeScreenY0) * 0.34f)
                       : (h * 0.38f);
  m_pointerNormX = std::clamp((clientX - cx) / std::max(160.0f, w * 0.22f), -1.0f, 1.0f);
  m_pointerNormY = std::clamp((cy - clientY) / std::max(140.0f, h * 0.28f), -1.0f, 1.0f);
}

void ClassroomSceneD3D11::ComputeCamera(float dtSec) {
  const float cw = static_cast<float>(std::max(1u, m_width));
  const float ch = static_cast<float>(std::max(1u, m_height));

  const float kSmooth = dtSec > 0.0f ? std::min(1.0f, dtSec * 10.0f) : 1.0f;
  m_curAnchorX += (m_targetAnchorX - m_curAnchorX) * kSmooth;

  // Exact Spec Section 3.3 projectClassroom framing (shared bounds, zero jump on switch).
  const float baseScale = std::max(cw / kStageBoundsW, ch / kStageBoundsH);
  const float scale = baseScale * std::max(1.0f, m_framing.stageZoom);
  const float viewW = cw / scale;
  const float viewH = ch / scale;

  const float minCamX = kStageBoundsX;
  const float maxCamX = std::max(kStageBoundsX, kStageBoundsX + kStageBoundsW - viewW);
  const float defaultCamX = kStageBoundsX + (kStageBoundsW - viewW) * 0.42f;
  m_roomCam.x = std::clamp(defaultCamX - m_framing.stageOffsetX, minCamX, maxCamX);

  const float minCamY = kStageBoundsY;
  const float maxCamY = std::max(kStageBoundsY, kStageBoundsY + kStageBoundsH - viewH);
  const float defaultCamY = kStageBoundsY + (kStageBoundsH - viewH) * 0.46f;
  m_roomCam.y = std::clamp(defaultCamY - m_framing.stageOffsetY, minCamY, maxCamY);

  m_roomCam.w = viewW;
  m_roomCam.h = viewH;
  BuildOrtho2d(m_roomCam.x, m_roomCam.y, m_roomCam.w, m_roomCam.h, m_roomMvp);
}

bool ClassroomSceneD3D11::EnsureCloseUpLoaded() {
  if (m_closeup.skeleton && m_closeLoadedForPlana == m_isPlana) return true;
  // Release only old _spr GPU/Spine resources; NEVER call ResetCloseUp() here or m_workInPending gets wiped!
  ReleaseCloseUpResources();

  // Never hide Weapon on arona_spr / NP0035_spr so Plana's Close-Up umbrella stays visible.
  const fs::path base = m_assetsDir / (m_isPlana ? L"NP0035_spr" : L"arona_spr");
  if (!LoadSkeleton(base.wstring() + L".skel", base.wstring() + L".atlas", m_closeup, 0.16f)) {
    return false;
  }

  m_closeLoadedForPlana = m_isPlana;
  m_closeup.skeleton->setToSetupPose();
  PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 0, "Idle_01", true);
  m_closeup.state->apply(*m_closeup.skeleton);
  m_closeup.skeleton->updateWorldTransform(spine::Physics_Reset);

  float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
  int hits = 0;
  std::vector<float> verts;
  auto& slots = m_closeup.skeleton->getSlots();
  for (size_t i = 0; i < slots.size(); ++i) {
    spine::Slot* s = slots[i];
    if (!s || s->getColor().a <= 0.01f) continue;
    spine::Attachment* att = s->getAttachment();
    if (!att) continue;

    if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
      auto* mesh = static_cast<spine::MeshAttachment*>(att);
      const size_t len = mesh->getWorldVerticesLength();
      if (len < 6) continue;
      verts.resize(len);
      mesh->computeWorldVertices(*s, 0, len, verts.data(), 0, 2);
      for (size_t v = 0; v < len; v += 2) {
        minX = std::min(minX, verts[v]);
        maxX = std::max(maxX, verts[v]);
        minY = std::min(minY, verts[v + 1]);
        maxY = std::max(maxY, verts[v + 1]);
      }
      ++hits;
    } else if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
      auto* reg = static_cast<spine::RegionAttachment*>(att);
      verts.resize(8);
      reg->computeWorldVertices(*s, verts.data(), 0, 2);
      for (size_t v = 0; v < 8; v += 2) {
        minX = std::min(minX, verts[v]);
        maxX = std::max(maxX, verts[v]);
        minY = std::min(minY, verts[v + 1]);
        maxY = std::max(maxY, verts[v + 1]);
      }
      ++hits;
    }
  }
  if (hits > 0 && (maxX - minX) > 100.0f && (maxY - minY) > 100.0f) {
    m_closeBounds = {minX, minY, maxX - minX, maxY - minY};
  } else {
    m_closeBounds = {-560.0f, -820.0f, 1120.0f, 2170.0f};
  }

  m_touchEyeBone = m_closeup.skeleton->findBone("Touch_Eye");
  m_touchPointBone = m_closeup.skeleton->findBone("Touch_Point");
  InitCloseUpLipSync();
  ComputeCloseUpCamera();
  return true;
}

void ClassroomSceneD3D11::InitCloseUpLipSync() {
  m_lipMouthSlots.clear();
  m_lipClosed = {};
  m_lipOpen = {};
  m_lipMouthBone = nullptr;
  m_lipSyncReady = false;
  m_lipMorph = 0.0f;

  if (!m_closeup.skeleton || !m_closeup.skeletonData) return;
  spine::Skin* skin = m_closeup.skeletonData->getDefaultSkin();
  if (!skin) return;

  const std::string wantClosed = m_isPlana ? "Mouth_10" : "Mouse_01";
  const std::string wantOpen = m_isPlana ? "Mouth_12" : "Mouse_04";
  bool foundClosed = false;
  bool foundOpen = false;

  auto& slots = m_closeup.skeleton->getSlots();
  for (size_t i = 0; i < slots.size(); ++i) {
    const std::string slotName = slots[i]->getData().getName().buffer();
    bool isMouthSlot = IsMouthIdentifier(slotName);

    spine::Skin::AttachmentMap::Entries entries = skin->getAttachments();
    while (entries.hasNext()) {
      auto entry = entries.next();
      if (entry._slotIndex != i || !entry._attachment) continue;
      const std::string aName = entry._name.buffer();
      if (IsMouthIdentifier(aName)) isMouthSlot = true;
      if (!foundClosed && aName == wantClosed) {
        m_lipClosed = {i, entry._attachment};
        foundClosed = true;
      } else if (!foundOpen && aName == wantOpen) {
        m_lipOpen = {i, entry._attachment};
        foundOpen = true;
      }
    }
    if (isMouthSlot) m_lipMouthSlots.push_back(i);
  }

  if (foundClosed && foundOpen && !m_lipMouthSlots.empty()) {
    spine::Slot* mSlot = slots[m_lipClosed.slotIndex];
    if (mSlot && IsMouthIdentifier(mSlot->getBone().getData().getName().buffer())) {
      m_lipMouthBone = &mSlot->getBone();
    }
    m_lipSyncReady = true;
  }
}

size_t ClassroomSceneD3D11::StartVoiceLipSync(const fs::path& voiceFile) {
  m_lipEnvelope = AudioEngine::decodeRmsEnvelope30Hz(voiceFile);
  m_lipVoiceTime = 0.0f;
  m_lipExternalTimeSec = 0.0f;
  m_lipFast = 0.0f;
  m_lipSlow = 0.0f;
  m_lipOpenEma = 0.0f;
  m_voiceSpeaking = true;
  return m_lipEnvelope.size();
}

void ClassroomSceneD3D11::SetVoicePlaybackTime(float posSec) {
  if (std::isfinite(posSec) && posSec >= 0.0f) {
    m_lipExternalTimeSec = posSec;
  }
}

void ClassroomSceneD3D11::SetVoiceSpeaking(bool speaking) {
  if (speaking && !m_voiceSpeaking) {
    m_lipVoiceTime = 0.0f;
  }
  if (!speaking) {
    m_lipExternalTimeSec = -1.0f;
  }
  m_voiceSpeaking = speaking;
}

void ClassroomSceneD3D11::UpdateCloseUpLipSync(float dtSec) {
  if (!m_lipSyncReady) return;
  const float step = std::clamp(dtSec, 0.016f, 0.1f);

  // Exact StudioUiHtml.h:L4506-L4556 lip-sync dual-EMA follower & blend ramp.
  if (!m_voiceSpeaking) {
    m_lipFast = 0.0f;
    m_lipSlow = 0.0f;
    m_lipOpenEma = 0.0f;
    if (m_lipMorph > 0.001f) {
      m_lipMorph = std::max(0.0f, m_lipMorph - step / 0.165f);
    } else {
      m_lipMorph = 0.0f;
      m_lipActiveBlend = std::max(0.0f, m_lipActiveBlend - step / 0.14f);
    }
    return;
  }

  m_lipActiveBlend = std::min(1.0f, m_lipActiveBlend + step / 0.08f);
  m_lipVoiceTime += dtSec;
  const float sampleTime = (m_lipExternalTimeSec >= 0.0f) ? m_lipExternalTimeSec : m_lipVoiceTime;

  float rawSample = 0.0f;
  if (!m_lipEnvelope.empty()) {
    const float fIdx = sampleTime * 30.0f;
    const size_t i0 = static_cast<size_t>(std::floor(std::max(0.0f, fIdx)));
    if (i0 < m_lipEnvelope.size()) {
      const size_t i1 = std::min(m_lipEnvelope.size() - 1, i0 + 1);
      const float frac = fIdx - static_cast<float>(i0);
      rawSample = m_lipEnvelope[i0] + (m_lipEnvelope[i1] - m_lipEnvelope[i0]) * frac;
    }
  }

  const float fastRate = (rawSample > m_lipFast) ? std::min(1.0f, step * 22.0f)
                                                 : std::min(1.0f, step * 13.0f);
  m_lipFast += (rawSample - m_lipFast) * fastRate;
  m_lipSlow += (rawSample - m_lipSlow) * std::min(1.0f, step * 4.0f);

  const float thresh = std::max(0.068f, m_lipSlow * 0.72f);
  const float targetOpen = std::clamp((m_lipFast - thresh) / 0.19f, 0.0f, 1.0f);
  const float openRate = (targetOpen > m_lipOpenEma) ? std::min(1.0f, step * 18.0f)
                                                     : std::min(1.0f, step * 11.0f);
  m_lipOpenEma += (targetOpen - m_lipOpenEma) * openRate;

  const float targetMorph = (m_lipOpenEma <= 0.04f) ? 0.0f : std::pow(m_lipOpenEma, 0.85f);
  if (targetMorph > m_lipMorph) {
    m_lipMorph = std::min(targetMorph, m_lipMorph + step / 0.125f);
  } else {
    m_lipMorph = std::max(targetMorph, m_lipMorph - step / 0.165f);
  }
}

void ClassroomSceneD3D11::ApplyCloseUpLipSyncOverride(std::vector<SavedMouthSlot>& saved,
                                                      float& savedBoneScaleX) {
  saved.clear();
  savedBoneScaleX = m_lipMouthBone ? m_lipMouthBone->getScaleX() : 1.0f;
  if (!m_closeup.skeleton || !m_lipSyncReady) return;
  if (m_lipActiveBlend <= 0.001f && m_lipMorph <= 0.001f) return;

  auto& slots = m_closeup.skeleton->getSlots();
  saved.reserve(m_lipMouthSlots.size());
  for (size_t sIdx : m_lipMouthSlots) {
    if (sIdx < slots.size() && slots[sIdx]) {
      saved.push_back({sIdx, slots[sIdx]->getAttachment(), slots[sIdx]->getColor().a});
      slots[sIdx]->setAttachment(nullptr);
    }
  }

  const float baseScaleX = m_lipMouthBone ? m_lipMouthBone->getData().getScaleX() : 1.0f;
  if (m_lipMorph <= 0.01f) {
    if (m_lipMouthBone) m_lipMouthBone->setScaleX(baseScaleX);
    if (m_lipClosed.slotIndex < slots.size()) {
      slots[m_lipClosed.slotIndex]->setAttachment(m_lipClosed.attachment);
      slots[m_lipClosed.slotIndex]->getColor().a = 1.0f;
    }
  } else if (m_lipMorph < 0.34f) {
    const float u = m_lipMorph / 0.34f;
    const float t = u * u * (3.0f - 2.0f * u);
    if (m_lipMouthBone) {
      m_lipMouthBone->setScaleX(baseScaleX * (0.22f + 0.30f * t));
    }
    if (m_lipClosed.slotIndex != m_lipOpen.slotIndex) {
      if (m_lipClosed.slotIndex < slots.size()) {
        slots[m_lipClosed.slotIndex]->setAttachment(m_lipClosed.attachment);
        slots[m_lipClosed.slotIndex]->getColor().a = 1.0f - t;
      }
      if (m_lipOpen.slotIndex < slots.size()) {
        slots[m_lipOpen.slotIndex]->setAttachment(m_lipOpen.attachment);
        slots[m_lipOpen.slotIndex]->getColor().a = t;
      }
    } else if (m_lipOpen.slotIndex < slots.size()) {
      slots[m_lipOpen.slotIndex]->setAttachment(m_lipOpen.attachment);
      slots[m_lipOpen.slotIndex]->getColor().a = 1.0f;
    }
  } else {
    const float u2 = std::clamp((m_lipMorph - 0.34f) / 0.66f, 0.0f, 1.0f);
    const float t2 = u2 * u2 * (3.0f - 2.0f * u2);
    if (m_lipMouthBone) {
      m_lipMouthBone->setScaleX(baseScaleX * (0.52f + 0.48f * t2));
    }
    if (m_lipOpen.slotIndex < slots.size()) {
      slots[m_lipOpen.slotIndex]->setAttachment(m_lipOpen.attachment);
      slots[m_lipOpen.slotIndex]->getColor().a = 1.0f;
    }
  }

  if (m_lipMouthBone) {
    m_closeup.skeleton->updateWorldTransform(spine::Physics_None);
  }
}

void ClassroomSceneD3D11::RestoreCloseUpLipSyncOverride(const std::vector<SavedMouthSlot>& saved,
                                                        float savedBoneScaleX) {
  if (!m_closeup.skeleton || saved.empty()) return;
  auto& slots = m_closeup.skeleton->getSlots();
  for (const auto& s : saved) {
    if (s.slotIndex < slots.size() && slots[s.slotIndex]) {
      slots[s.slotIndex]->setAttachment(s.attachment);
      slots[s.slotIndex]->getColor().a = s.alpha;
    }
  }
  if (m_lipMouthBone) {
    m_lipMouthBone->setScaleX(savedBoneScaleX);
  }
}

void ClassroomSceneD3D11::SetExpression(const std::string& exprId) {
  if (!m_closeup.state || !m_closeup.skeletonData || exprId.empty()) return;
  if (m_exprBlinkResetActive) {
    m_closeup.state->setEmptyAnimation(4, 0.12f);
    m_exprBlinkResetActive = false;
  }
  if (spine::TrackEntry* te =
          PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 3, exprId,
                                false)) {
    te->setMixDuration(0.28f);
    m_activeExpr = exprId;
  }
}

void ClassroomSceneD3D11::ClearExpression(bool blinkMasked) {
  if (!m_closeup.state || !m_closeup.skeletonData) {
    m_activeExpr.clear();
    return;
  }
  if (blinkMasked && !m_activeExpr.empty()) {
    if (spine::TrackEntry* te =
            PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 4,
                                  "Eye_Close_01", false)) {
      te->setMixDuration(0.08f);
      const float animDur = te->getAnimation()->getDuration();
      if (animDur > 0.04f) {
        te->setTimeScale(std::clamp(animDur / 0.16f, 0.45f, 1.0f));
      }
      m_exprBlinkResetActive = true;
      m_exprBlinkResetTimer = 0.0f;
      m_exprTrack3Cleared = false;
      return;
    }
  }
  m_closeup.state->setEmptyAnimation(3, 0.35f);
  m_activeExpr.clear();
}

void ClassroomSceneD3D11::UpdateCloseUpExprReset(float dtSec) {
  if (!m_closeup.state || !m_closeup.skeletonData || !m_exprBlinkResetActive) return;

  // Strictly blink-masked Track 3 expression clear (StudioUiHtml.h:L5414-L5436).
  // Idle_01 already animates natural two-eye blinking for both Arona and Plana.
  m_exprBlinkResetTimer += dtSec;
  if (!m_exprTrack3Cleared && m_exprBlinkResetTimer >= 0.110f) {
    m_closeup.state->setEmptyAnimation(3, 0.06f);
    m_activeExpr.clear();
    m_exprTrack3Cleared = true;
  }
  if (m_exprBlinkResetTimer >= 0.240f) {
    m_closeup.state->setEmptyAnimation(4, 0.18f);
    m_exprBlinkResetActive = false;
  }
}

void ClassroomSceneD3D11::UpdateCloseUpBoneTracking(float dtSec) {
  // Exact 1:1 port of StudioUiHtml.h:L4202-L4227 (world-to-local offset respecting parent rotation).
  const bool looking = (m_closePtrMode == ClosePointerMode::Look);
  const bool patting = (m_closePtrMode == ClosePointerMode::Pat);

  const float eyeTx = looking ? m_pointerNormX * m_framing.closeupEyeStrength : 0.0f;
  const float eyeTy = looking ? m_pointerNormY * m_framing.closeupEyeStrength : 0.0f;
  const float patTx = patting ? m_pointerNormX * m_framing.closeupPatStrength : 0.0f;
  const float patTy = patting ? m_pointerNormY * m_framing.closeupPatStrength : 0.0f;

  const float kEye = dtSec > 0.0f ? std::min(1.0f, dtSec * (looking ? 12.0f : 8.0f)) : 1.0f;
  const float kPat = dtSec > 0.0f ? std::min(1.0f, dtSec * (patting ? 12.0f : 8.0f)) : 1.0f;
  m_eyeLerpX += (eyeTx - m_eyeLerpX) * kEye;
  m_eyeLerpY += (eyeTy - m_eyeLerpY) * kEye;
  m_patLerpX += (patTx - m_patLerpX) * kPat;
  m_patLerpY += (patTy - m_patLerpY) * kPat;

  const float unit = (m_closeBounds.h > 1.0f ? m_closeBounds.h : 2000.0f) * 0.01f;
  auto applyBoneWorldOffset = [unit](spine::Bone* bone, float lx, float ly,
                                     float multX, float multY, float capX, float capY) {
    if (!bone || !bone->getParent()) return;
    if (std::abs(lx) < 0.0005f && std::abs(ly) < 0.0005f) return;
    const float dxW = std::clamp(lx * unit * multX, -capX, capX);
    const float dyW = std::clamp(ly * unit * multY, -capY, capY);
    float localX = 0.0f;
    float localY = 0.0f;
    bone->getParent()->worldToLocal(bone->getWorldX() + dxW, bone->getWorldY() + dyW,
                                    localX, localY);
    bone->setX(localX);
    bone->setY(localY);
  };

  applyBoneWorldOffset(m_touchEyeBone, m_eyeLerpX, m_eyeLerpY, 1.1f, 0.8f, unit * 1.4f, unit * 1.0f);
  applyBoneWorldOffset(m_touchPointBone, m_patLerpX, m_patLerpY, 0.9f, 0.65f, unit * 1.2f, unit * 0.85f);
}

void ClassroomSceneD3D11::ComputeCloseUpCamera() {
  const float cw = static_cast<float>(std::max(1u, m_width));
  const float ch = static_cast<float>(std::max(1u, m_height));

  // Exact Spec Section 3.3 projectCloseUp framing.
  const float viewH = (m_closeBounds.h * 0.72f) / std::max(0.5f, m_framing.closeupScale);
  const float viewW = viewH * (cw / ch);
  const float charCx = m_closeBounds.x + m_closeBounds.w * 0.5f;
  const float topY = m_closeBounds.y + m_closeBounds.h * 1.10f;
  const float camX = charCx - viewW * m_curAnchorX - m_framing.closeupOffsetX * 1.6f;
  const float camY = (topY - viewH) - m_framing.closeupOffsetY * 1.6f;

  m_closeCam = {camX, camY, viewW, viewH};
  BuildOrtho2d(camX, camY, viewW, viewH, m_closeMvp);

  const float wx0 = m_closeBounds.x + m_closeBounds.w * 0.14f;
  const float wx1 = m_closeBounds.x + m_closeBounds.w * 0.86f;
  const float wy0 = camY;
  const float wy1 = m_closeBounds.y + m_closeBounds.h;
  m_closeScreenX0 = ((wx0 - camX) / viewW) * cw;
  m_closeScreenX1 = ((wx1 - camX) / viewW) * cw;
  m_closeScreenY0 = std::max(0.0f, (1.0f - (wy1 - camY) / viewH) * ch);
  m_closeScreenY1 = std::min(ch, (1.0f - (wy0 - camY) / viewH) * ch);
  m_hasCloseScreenRect = (m_closeScreenX1 > m_closeScreenX0 + 20.0f);
}

int ClassroomSceneD3D11::ClassifyRoomSlotGroup(const std::string& slotName) const {
  if (m_bgSlotNames.contains(slotName)) return 0;
  if (m_companionSlotNames.contains(slotName)) return 2;
  if (m_isPlana && IsPlanaNighttimeAronaSlot(slotName)) return 2;
  return 1;
}

ClassroomSceneD3D11::CharBox ClassroomSceneD3D11::ExtractGroupBounds(
    spine::Skeleton& skeleton, int targetGroup) const {
  CharBox out{};
  float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
  std::vector<float> verts;
  auto& drawOrder = skeleton.getDrawOrder();
  for (size_t i = 0; i < drawOrder.size(); ++i) {
    spine::Slot* s = drawOrder[i];
    if (!s || s->getColor().a <= 0.05f) continue;
    spine::Attachment* att = s->getAttachment();
    if (!att) continue;
    if (ClassifyRoomSlotGroup(s->getData().getName().buffer()) != targetGroup) continue;

    size_t count = 0;
    if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
      verts.resize(8);
      static_cast<spine::RegionAttachment*>(att)->computeWorldVertices(*s, verts.data(), 0, 2);
      count = 8;
    } else if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
      auto* mesh = static_cast<spine::MeshAttachment*>(att);
      const size_t len = mesh->getHullLength() > 0 ? mesh->getHullLength()
                                                   : mesh->getWorldVerticesLength();
      if (len < 6) continue;
      verts.resize(len);
      mesh->computeWorldVertices(*s, 0, len, verts.data(), 0, 2);
      count = len;
    }
    const size_t step = count > 32 ? 4 : 2;
    for (size_t k = 0; k + 1 < count; k += step) {
      const float wx = verts[k];
      const float wy = verts[k + 1];
      if (!std::isfinite(wx) || !std::isfinite(wy)) continue;
      minX = std::min(minX, wx);
      maxX = std::max(maxX, wx);
      minY = std::min(minY, wy);
      maxY = std::max(maxY, wy);
    }
  }
  if (maxY > minY + 1.0f && maxX >= minX) {
    out.cx = (minX + maxX) * 0.5f;
    out.cy = (minY + maxY) * 0.5f;
    out.w = std::max(40.0f, maxX - minX);
    out.h = maxY - minY;
    out.valid = true;
  }
  return out;
}

ClassroomSceneD3D11::CharBox ClassroomSceneD3D11::ExtractCharBounds(
    spine::Skeleton& skeleton, SlotFilter filter) const {
  CharBox out{};
  float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
  std::vector<float> verts;
  auto& slots = skeleton.getSlots();
  for (size_t i = 0; i < slots.size(); ++i) {
    spine::Slot* s = slots[i];
    if (!s || s->getColor().a <= 0.05f) continue;
    spine::Attachment* att = s->getAttachment();
    if (!att) continue;
    if (filter == SlotFilter::NonBgOnly &&
        m_bgSlotNames.contains(s->getData().getName().buffer())) {
      continue;
    }
    if (filter == SlotFilter::BgOnly &&
        !m_bgSlotNames.contains(s->getData().getName().buffer())) {
      continue;
    }
    size_t count = 0;
    if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
      verts.resize(8);
      static_cast<spine::RegionAttachment*>(att)->computeWorldVertices(*s, verts.data(), 0, 2);
      count = 8;
    } else if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
      auto* mesh = static_cast<spine::MeshAttachment*>(att);
      const size_t len = mesh->getHullLength() > 0 ? mesh->getHullLength()
                                                   : mesh->getWorldVerticesLength();
      if (len < 6) continue;
      verts.resize(len);
      mesh->computeWorldVertices(*s, 0, len, verts.data(), 0, 2);
      count = len;
    }
    const size_t step = count > 32 ? 4 : 2;
    for (size_t k = 0; k + 1 < count; k += step) {
      const float wx = verts[k];
      const float wy = verts[k + 1];
      if (!std::isfinite(wx) || !std::isfinite(wy)) continue;
      minX = std::min(minX, wx);
      maxX = std::max(maxX, wx);
      minY = std::min(minY, wy);
      maxY = std::max(maxY, wy);
    }
  }
  if (maxY > minY + 1.0f && maxX >= minX) {
    out.cx = (minX + maxX) * 0.5f;
    out.cy = (minY + maxY) * 0.5f;
    out.w = std::max(40.0f, maxX - minX);
    out.h = maxY - minY;
    out.valid = true;
  }
  return out;
}

void ClassroomSceneD3D11::DrawSkeletonFiltered(ID3D11DeviceContext* ctx,
                                               spine::Skeleton& skeleton,
                                               const float mvp[16],
                                               bool pma,
                                               SlotFilter filter) {
  // Never detach attachments via setAttachment(nullptr): spine-cpp clears slot deform arrays
  // on setAttachment(), which breaks eyelid/face mesh deforms and ClippingAttachments.
  if (filter == SlotFilter::All) {
    m_renderer.draw(ctx, skeleton, mvp, pma);
    return;
  }

  auto& slots = skeleton.getSlots();
  std::vector<std::pair<spine::Slot*, float>> savedAlpha;
  savedAlpha.reserve(slots.size());

  for (size_t i = 0; i < slots.size(); ++i) {
    spine::Slot* s = slots[i];
    if (!s) continue;
    bool filteredOut = false;
    if (filter == SlotFilter::BgOnly) {
      filteredOut = !m_bgSlotNames.contains(s->getData().getName().buffer());
    } else if (filter == SlotFilter::NonBgOnly) {
      filteredOut = m_bgSlotNames.contains(s->getData().getName().buffer());
    }
    if (filteredOut && s->getColor().a > 0.0f) {
      savedAlpha.emplace_back(s, s->getColor().a);
      s->getColor().a = 0.0f;
    }
  }

  m_renderer.draw(ctx, skeleton, mvp, pma);

  for (const auto& [slot, a] : savedAlpha) {
    slot->getColor().a = a;
  }
}

void ClassroomSceneD3D11::DrawSkeletonRun(ID3D11DeviceContext* ctx,
                                          spine::Skeleton& skeleton,
                                          const float mvp[16],
                                          bool pma,
                                          size_t drawOrderStart,
                                          size_t drawOrderEnd) {
  auto& drawOrder = skeleton.getDrawOrder();
  std::vector<std::pair<spine::Slot*, float>> savedAlpha;
  savedAlpha.reserve(drawOrder.size());

  for (size_t i = 0; i < drawOrder.size(); ++i) {
    spine::Slot* s = drawOrder[i];
    if (!s) continue;
    const bool inRun = (i >= drawOrderStart && i < drawOrderEnd);
    if (!inRun && s->getColor().a > 0.0f) {
      savedAlpha.emplace_back(s, s->getColor().a);
      s->getColor().a = 0.0f;
    }
  }

  m_renderer.draw(ctx, skeleton, mvp, pma);

  for (const auto& [slot, a] : savedAlpha) {
    slot->getColor().a = a;
  }
}

void ClassroomSceneD3D11::DrawHoloTriangles(ID3D11DeviceContext* ctx,
                                            const CharBox& charBox,
                                            const CameraRect& cam,
                                            const float col[3],
                                            float effGlow,
                                            float alphaAmt,
                                            int layer) {
  if (!ctx || !m_holoTriPs || !m_holoTriVb || !charBox.valid) return;
  if (effGlow <= 0.01f || alphaAmt <= 0.015f) return;

  const float totalMs = std::clamp(m_framing.holoDurationMs, 400.0f, 2400.0f);
  float phaseMs = std::max(380.0f, totalMs * 0.96f);
  if (m_closeMode == CloseUpMode::Demat) {
    phaseMs = std::max(120.0f, totalMs * 0.28f);
  } else if (m_closeMode == CloseUpMode::Exiting) {
    phaseMs = std::max(240.0f, totalMs * 0.42f);
  } else if (m_closeMode == CloseUpMode::ReturnMat) {
    phaseMs = std::max(280.0f, totalMs * 0.48f);
  }
  const float phaseP =
      std::clamp(((m_holoClock - m_holoPhaseStart) * 1000.0f) / phaseMs, 0.0f, 1.0f);
  const float seed = m_holoPhaseSeed + static_cast<float>(layer) * 97.1f;
  const float sizeScale = std::min(1.45f, 0.65f + m_framing.holoGlow * 0.35f);
  constexpr float kQuads[4][2] = {{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}};
  constexpr float kQuadVerts[6][2] = {{-2.4f, -2.4f}, {2.4f, -2.4f}, {2.4f, 2.4f},
                                      {-2.4f, -2.4f}, {2.4f, 2.4f},  {-2.4f, 2.4f}};
  const int count = (layer == 0) ? 4 : 8;
  const int heroIdx = static_cast<int>(std::floor(TriHash(seed + 0.7f) * 4.0f)) % 4;
  const float spanX = std::max(charBox.w, charBox.h * 0.58f);
  const float spanY = charBox.h;

  HoloTriVert verts[kMaxHoloTriCount * 6];
  size_t vertCount = 0;

  for (int i = 0; i < count; ++i) {
    const float s = seed + static_cast<float>(i) * 31.7f;
    const float qx = kQuads[i % 4][0];
    const float qy = kQuads[i % 4][1];
    const float startT =
        (layer == 0) ? (0.04f + TriHash(s + 1.1f) * 0.16f) : (0.10f + TriHash(s + 1.1f) * 0.24f);
    const float rawLifeT =
        (layer == 0) ? (0.62f + TriHash(s + 2.3f) * 0.22f) : (0.54f + TriHash(s + 2.3f) * 0.24f);
    const float lifeT = std::max(0.15f, std::min(rawLifeT, 0.98f - startT));
    const float u = (phaseP - startT) / lifeT;
    if (u <= 0.001f || u >= 0.999f) continue;

    const float scaleEnv = std::pow(std::sin(u * kPi), 0.70f);
    const float nx =
        qx * ((layer == 0) ? (0.05f + TriHash(s + 3.7f) * 0.22f) : (0.08f + TriHash(s + 3.7f) * 0.28f));
    const float ny =
        qy * ((layer == 0) ? (0.05f + TriHash(s + 5.3f) * 0.22f) : (0.05f + TriHash(s + 5.3f) * 0.28f));
    const float vx =
        qx * ((layer == 0) ? (0.01f + TriHash(s + 7.1f) * 0.03f) : (0.02f + TriHash(s + 7.1f) * 0.06f));
    const float vy =
        (layer == 0) ? (0.02f + TriHash(s + 9.7f) * 0.03f) : (0.07f + TriHash(s + 9.7f) * 0.09f);
    const float dir = TriHash(s + 11.3f) > 0.5f ? 1.0f : -1.0f;
    const float baseR = (layer == 0) ? (0.052f + TriHash(s + 13.9f) * 0.042f)
                                     : (0.012f + TriHash(s + 13.9f) * 0.013f);
    const float radius = spanY * baseR * sizeScale * scaleEnv;
    if (radius <= 0.5f) continue;

    const float cx = charBox.cx + (nx + vx * u) * spanX;
    const float cy = charBox.cy + (ny + vy * u) * spanY;
    const bool isHero = (layer == 0 && i == heroIdx);
    const float baseAlpha =
        (layer == 0) ? (isHero ? 0.84f : (0.42f + TriHash(s + 17.3f) * 0.24f))
                     : (0.86f + TriHash(s + 17.3f) * 0.12f);
    const float triAlpha = std::min(0.96f, baseAlpha * scaleEnv * std::min(1.25f, effGlow) * alphaAmt);
    if (triAlpha <= 0.02f) continue;
    const float shade = (layer == 0) ? (isHero ? 0.85f : (0.18f + TriHash(s + 19.1f) * 0.45f))
                                     : (0.45f + TriHash(s + 19.1f) * 0.55f);

    for (int v = 0; v < 6; ++v) {
      const float lx = kQuadVerts[v][0];
      const float ly = kQuadVerts[v][1];
      verts[vertCount++] = {cx + lx * radius, cy + ly * dir * radius, lx, ly, triAlpha, shade};
    }
  }
  if (vertCount == 0) return;

  D3D11_MAPPED_SUBRESOURCE vbMap{};
  if (FAILED(ctx->Map(m_holoTriVb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &vbMap))) return;
  std::memcpy(vbMap.pData, verts, vertCount * sizeof(HoloTriVert));
  ctx->Unmap(m_holoTriVb.Get(), 0);

  const bool isPink = col[0] > col[2];
  const float col2[3] = {isPink ? 0.76f : 0.72f, isPink ? 0.74f : 0.93f, 1.0f};
  const float blendZero[4] = {0, 0, 0, 0};

  UINT stride = sizeof(HoloTriVert);
  UINT offset = 0;
  ID3D11Buffer* vb = m_holoTriVb.Get();
  ID3D11Buffer* cb = m_holoTriCb.Get();
  ctx->IASetInputLayout(m_holoTriLayout.Get());
  ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
  ctx->VSSetShader(m_holoTriVs.Get(), nullptr, 0);
  ctx->PSSetShader(m_holoTriPs.Get(), nullptr, 0);
  ctx->VSSetConstantBuffers(0, 1, &cb);
  ctx->PSSetConstantBuffers(0, 1, &cb);
  ctx->RSSetState(m_holoRaster.Get());
  ctx->OMSetDepthStencilState(m_holoDepth.Get(), 0);
  ctx->OMSetBlendState(m_holoBlendAdd.Get(), blendZero, 0xFFFFFFFF);

  for (int pass = 0; pass < 2; ++pass) {
    D3D11_MAPPED_SUBRESOURCE cbMap{};
    if (SUCCEEDED(ctx->Map(m_holoTriCb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &cbMap))) {
      auto* c = static_cast<HoloTriCB*>(cbMap.pData);
      c->camRect[0] = cam.x;
      c->camRect[1] = cam.y;
      c->camRect[2] = cam.w;
      c->camRect[3] = cam.h;
      c->color[0] = col[0];
      c->color[1] = col[1];
      c->color[2] = col[2];
      c->passIdx = static_cast<float>(pass);
      c->color2[0] = col2[0];
      c->color2[1] = col2[1];
      c->color2[2] = col2[2];
      c->pad = 0.0f;
      ctx->Unmap(m_holoTriCb.Get(), 0);
    }
    ctx->Draw(static_cast<UINT>(vertCount), 0);
  }
}

void ClassroomSceneD3D11::DrawSkeletonRunWithHolo(ID3D11DeviceContext* ctx,
                                                  ID3D11RenderTargetView* targetRtv,
                                                  spine::Skeleton& skeleton,
                                                  const float mvp[16],
                                                  const CameraRect& cam,
                                                  bool pma,
                                                  size_t drawOrderStart,
                                                  size_t drawOrderEnd,
                                                  const CharBox& groupBox,
                                                  const float col[3],
                                                  float mixAmt,
                                                  float glowAmt,
                                                  float alphaAmt,
                                                  bool drawBackTris,
                                                  bool drawFrontTris) {
  const float effGlow = glowAmt * m_framing.holoGlow;
  if ((mixAmt <= 0.005f && effGlow <= 0.005f) || !EnsureHoloTarget()) {
    DrawSkeletonRun(ctx, skeleton, mvp, pma, drawOrderStart, drawOrderEnd);
    return;
  }

  D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
  if (drawBackTris && groupBox.valid) {
    ctx->OMSetRenderTargets(1, &targetRtv, nullptr);
    ctx->RSSetViewports(1, &vp);
    DrawHoloTriangles(ctx, groupBox, cam, col, effGlow, alphaAmt, 0);
  }

  const float prevAlpha = skeleton.getColor().a;
  skeleton.getColor().a = 1.0f;
  ID3D11ShaderResourceView* nullSrv = nullptr;
  ctx->PSSetShaderResources(0, 1, &nullSrv);
  ID3D11RenderTargetView* holoRtv = m_holoRtv.Get();
  ctx->OMSetRenderTargets(1, &holoRtv, nullptr);
  ctx->RSSetViewports(1, &vp);
  const float clearZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  ctx->ClearRenderTargetView(holoRtv, clearZero);
  DrawSkeletonRun(ctx, skeleton, mvp, pma, drawOrderStart, drawOrderEnd);
  skeleton.getColor().a = prevAlpha;

  ctx->OMSetRenderTargets(1, &targetRtv, nullptr);
  ctx->RSSetViewports(1, &vp);
  const float yMinUv = groupBox.valid
      ? std::clamp(((groupBox.cy - groupBox.h * 0.5f) - cam.y) / std::max(1.0f, cam.h), 0.0f, 1.0f)
      : 0.0f;
  const float yMaxUv = groupBox.valid
      ? std::clamp(((groupBox.cy + groupBox.h * 0.5f) - cam.y) / std::max(1.0f, cam.h),
                   yMinUv + 0.05f, 1.0f)
      : 1.0f;

  D3D11_MAPPED_SUBRESOURCE mapped{};
  if (SUCCEEDED(ctx->Map(m_holoCompCb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
    auto* cb = static_cast<HoloCompCB*>(mapped.pData);
    cb->yRange[0] = yMinUv;
    cb->yRange[1] = yMaxUv;
    cb->mixAmt = std::clamp(mixAmt, 0.0f, 1.0f);
    cb->glowAmt = std::clamp(effGlow, 0.0f, 1.4f);
    cb->color[0] = col[0];
    cb->color[1] = col[1];
    cb->color[2] = col[2];
    cb->alphaAmt = std::clamp(alphaAmt, 0.0f, 1.0f);
    cb->timeSec = m_holoClock;
    cb->pad[0] = cb->pad[1] = cb->pad[2] = 0.0f;
    ctx->Unmap(m_holoCompCb.Get(), 0);
  }

  const float blendZero[4] = {0, 0, 0, 0};
  ID3D11Buffer* cb = m_holoCompCb.Get();
  ID3D11SamplerState* samp = m_holoSampler.Get();
  ID3D11ShaderResourceView* srv = m_holoSrv.Get();
  ctx->IASetInputLayout(nullptr);
  ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  ctx->VSSetShader(m_holoCompVs.Get(), nullptr, 0);
  ctx->PSSetShader(m_holoCompPs.Get(), nullptr, 0);
  ctx->PSSetConstantBuffers(0, 1, &cb);
  ctx->PSSetSamplers(0, 1, &samp);
  ctx->PSSetShaderResources(0, 1, &srv);
  ctx->RSSetState(m_holoRaster.Get());
  ctx->OMSetDepthStencilState(m_holoDepth.Get(), 0);
  ctx->OMSetBlendState(m_holoBlendPma.Get(), blendZero, 0xFFFFFFFF);
  ctx->Draw(3, 0);
  ctx->PSSetShaderResources(0, 1, &nullSrv);

  if (drawFrontTris && groupBox.valid) {
    DrawHoloTriangles(ctx, groupBox, cam, col, effGlow, alphaAmt, 1);
  }
}

void ClassroomSceneD3D11::DrawRoomDematSplit(ID3D11DeviceContext* ctx,
                                             ID3D11RenderTargetView* targetRtv) {
  auto& skel = *m_room.skeleton;
  auto& drawOrder = skel.getDrawOrder();
  const size_t total = drawOrder.size();
  if (total == 0) return;

  struct Run {
    int group;
    size_t start;
    size_t end;
  };
  std::vector<Run> runs;
  runs.reserve(16);

  size_t i = 0;
  while (i < total) {
    spine::Slot* s = drawOrder[i];
    if (!s || !s->getAttachment() || s->getColor().a <= 0.005f) {
      ++i;
      continue;
    }
    const int g = ClassifyRoomSlotGroup(s->getData().getName().buffer());
    const size_t start = i;
    ++i;
    while (i < total) {
      spine::Slot* sn = drawOrder[i];
      if (!sn || !sn->getAttachment() || sn->getColor().a <= 0.005f) {
        ++i;
        continue;
      }
      if (ClassifyRoomSlotGroup(sn->getData().getName().buffer()) != g) break;
      ++i;
    }
    runs.push_back({g, start, i});
  }

  // Unified CharBox + first/last run indices per hologram group (1 = primary, 2 = companion/alt).
  int firstRun[3] = {-1, -1, -1};
  int lastRun[3] = {-1, -1, -1};
  for (int r = 0; r < static_cast<int>(runs.size()); ++r) {
    const int g = runs[static_cast<size_t>(r)].group;
    if (firstRun[g] < 0) firstRun[g] = r;
    lastRun[g] = r;
  }

  const CharBox box1 = (firstRun[1] >= 0) ? ExtractGroupBounds(skel, 1) : CharBox{};
  const CharBox box2 = (firstRun[2] >= 0) ? ExtractGroupBounds(skel, 2) : CharBox{};
  const float* mainCol = m_isPlana ? kPlanaHoloColor : kAronaHoloColor;
  const float* altCol = m_isPlana ? kAronaHoloColor : kPlanaHoloColor;

  for (int r = 0; r < static_cast<int>(runs.size()); ++r) {
    const auto& run = runs[static_cast<size_t>(r)];
    if (run.group == 0) {
      DrawSkeletonRun(ctx, skel, m_roomMvp, m_room.isPma, run.start, run.end);
    } else if (m_seatedAlpha > 0.01f) {
      const CharBox& box = (run.group == 2) ? box2 : box1;
      const float* col = (run.group == 2) ? altCol : mainCol;
      DrawSkeletonRunWithHolo(ctx, targetRtv, skel, m_roomMvp, m_roomCam, m_room.isPma, run.start,
                              run.end, box, col, m_seatedHoloMix, m_seatedHoloGlow, m_seatedAlpha,
                              r == firstRun[run.group], r == lastRun[run.group]);
    }
  }
}

void ClassroomSceneD3D11::DrawSkeletonWithHolo(ID3D11DeviceContext* ctx,
                                               ID3D11RenderTargetView* targetRtv,
                                               spine::Skeleton& skeleton,
                                               const float mvp[16],
                                               const CameraRect& cam,
                                               bool pma,
                                               SlotFilter filter,
                                               const float col[3],
                                               float mixAmt,
                                               float glowAmt,
                                               float alphaAmt) {
  const float effGlow = glowAmt * m_framing.holoGlow;
  if ((mixAmt <= 0.005f && effGlow <= 0.005f) || !EnsureHoloTarget()) {
    DrawSkeletonFiltered(ctx, skeleton, mvp, pma, filter);
    return;
  }

  const CharBox charBox =
      (effGlow > 0.01f && alphaAmt > 0.01f) ? ExtractCharBounds(skeleton, filter) : CharBox{};

  D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
  if (charBox.valid) {
    ctx->OMSetRenderTargets(1, &targetRtv, nullptr);
    ctx->RSSetViewports(1, &vp);
    DrawHoloTriangles(ctx, charBox, cam, col, effGlow, alphaAmt, 0);
  }

  const float prevAlpha = skeleton.getColor().a;
  skeleton.getColor().a = 1.0f;
  ID3D11ShaderResourceView* nullSrv = nullptr;
  ctx->PSSetShaderResources(0, 1, &nullSrv);
  ID3D11RenderTargetView* holoRtv = m_holoRtv.Get();
  ctx->OMSetRenderTargets(1, &holoRtv, nullptr);
  ctx->RSSetViewports(1, &vp);
  const float clearZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  ctx->ClearRenderTargetView(holoRtv, clearZero);
  DrawSkeletonFiltered(ctx, skeleton, mvp, pma, filter);
  skeleton.getColor().a = prevAlpha;

  ctx->OMSetRenderTargets(1, &targetRtv, nullptr);
  ctx->RSSetViewports(1, &vp);
  const float yMinUv = charBox.valid
      ? std::clamp(((charBox.cy - charBox.h * 0.5f) - cam.y) / std::max(1.0f, cam.h), 0.0f, 1.0f)
      : 0.0f;
  const float yMaxUv = charBox.valid
      ? std::clamp(((charBox.cy + charBox.h * 0.5f) - cam.y) / std::max(1.0f, cam.h),
                   yMinUv + 0.05f, 1.0f)
      : 1.0f;

  D3D11_MAPPED_SUBRESOURCE mapped{};
  if (SUCCEEDED(ctx->Map(m_holoCompCb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
    auto* cb = static_cast<HoloCompCB*>(mapped.pData);
    cb->yRange[0] = yMinUv;
    cb->yRange[1] = yMaxUv;
    cb->mixAmt = std::clamp(mixAmt, 0.0f, 1.0f);
    cb->glowAmt = std::clamp(effGlow, 0.0f, 1.4f);
    cb->color[0] = col[0];
    cb->color[1] = col[1];
    cb->color[2] = col[2];
    cb->alphaAmt = std::clamp(alphaAmt, 0.0f, 1.0f);
    cb->timeSec = m_holoClock;
    cb->pad[0] = cb->pad[1] = cb->pad[2] = 0.0f;
    ctx->Unmap(m_holoCompCb.Get(), 0);
  }

  const float blendZero[4] = {0, 0, 0, 0};
  ID3D11Buffer* cb = m_holoCompCb.Get();
  ID3D11SamplerState* samp = m_holoSampler.Get();
  ID3D11ShaderResourceView* srv = m_holoSrv.Get();
  ctx->IASetInputLayout(nullptr);
  ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  ctx->VSSetShader(m_holoCompVs.Get(), nullptr, 0);
  ctx->PSSetShader(m_holoCompPs.Get(), nullptr, 0);
  ctx->PSSetConstantBuffers(0, 1, &cb);
  ctx->PSSetSamplers(0, 1, &samp);
  ctx->PSSetShaderResources(0, 1, &srv);
  ctx->RSSetState(m_holoRaster.Get());
  ctx->OMSetDepthStencilState(m_holoDepth.Get(), 0);
  ctx->OMSetBlendState(m_holoBlendPma.Get(), blendZero, 0xFFFFFFFF);
  ctx->Draw(3, 0);
  ctx->PSSetShaderResources(0, 1, &nullSrv);

  if (charBox.valid) {
    DrawHoloTriangles(ctx, charBox, cam, col, effGlow, alphaAmt, 1);
  }
}

void ClassroomSceneD3D11::UpdateHologramState(float dtSec) {
  const float totalMs = std::clamp(m_framing.holoDurationMs, 400.0f, 2400.0f);
  const float reactMs = std::max(300.0f, std::round(totalMs * 0.30f));
  const float dematMs = std::max(120.0f, std::round(totalMs * 0.28f));
  const float matMs = std::max(380.0f, totalMs * 0.96f);
  const float holdMs = std::max(90.0f, totalMs * 0.213f);
  const float overlayEndMs = std::max(holdMs + 90.0f, totalMs * 0.415f);
  const float elapsed = std::max(0.0f, (m_holoClock - m_holoPhaseStart) * 1000.0f);

  if (m_closeMode == CloseUpMode::React) {
    m_seatedAlpha = 1.0f;
    m_seatedHoloMix = 0.0f;
    m_seatedHoloGlow = 0.0f;
    m_closeAlpha = 0.0f;
    m_bubbleOpacity = 1.0f;
    if (elapsed >= reactMs) {
      m_closeMode = CloseUpMode::Demat;
      m_holoPhaseStart = m_holoClock;
      m_holoPhaseSeed += 13.37f;
    }
  } else if (m_closeMode == CloseUpMode::Demat) {
    const float p = std::clamp(elapsed / dematMs, 0.0f, 1.0f);
    m_seatedHoloMix = std::min(1.0f, p * 2.4f);
    m_seatedHoloGlow = std::sin(p * kPi);
    m_seatedAlpha = p < 0.42f ? 1.0f : std::max(0.0f, 1.0f - (p - 0.42f) / 0.58f);
    m_closeAlpha = 0.0f;
    m_bubbleOpacity = std::max(0.0f, 1.0f - p * 1.8f);
    if (p >= 1.0f) {
      if (EnsureCloseUpLoaded()) {
        if (m_room.state) {
          for (size_t t = 2; t <= 6; ++t) m_room.state->clearTrack(t);
          m_room.state->setEmptyAnimation(1, 0.04f);
        }
        m_closeup.skeleton->setToSetupPose();
        m_closeup.state->clearTracks();
        PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 0, "Idle_01",
                              true);
        m_activeExpr.clear();
        m_seatedAlpha = 0.0f;
        m_seatedHoloMix = 0.0f;
        m_seatedHoloGlow = 0.0f;
        m_closeAlpha = 0.05f;
        m_holoMix = 1.0f;
        m_holoGlow = 1.0f;
        m_bubbleOpacity = 0.0f;
        m_closeMode = CloseUpMode::Mat;
        m_pendingHideBubble = true;  // Immediately clear classroom exit subtitle before _spr appears
        m_holoPhaseStart = m_holoClock;
        m_holoPhaseSeed += 17.91f;
        ComputeCloseUpCamera();
      } else {
        ResetCloseUp();
      }
    }
  } else if (m_closeMode == CloseUpMode::Mat) {
    m_seatedAlpha = 0.0f;
    const float p = std::clamp(elapsed / matMs, 0.0f, 1.0f);
    if (elapsed < holdMs) {
      const float hp = elapsed / holdMs;
      m_closeAlpha = std::min(1.0f, hp * 2.2f);
      m_holoMix = 1.0f;
      m_holoGlow = 0.45f + 0.55f * std::sin(std::min(1.0f, hp) * kPi * 0.85f);
      m_bubbleOpacity = 0.0f;
    } else {
      const float ovDp = std::clamp((elapsed - holdMs) / (overlayEndMs - holdMs), 0.0f, 1.0f);
      const float ovEase = 1.0f - (1.0f - ovDp) * (1.0f - ovDp);
      const float triDp =
          std::clamp((elapsed - holdMs) / std::max(1.0f, matMs - holdMs), 0.0f, 1.0f);
      const float triFade = std::pow(triDp, 1.45f);
      m_closeAlpha = 1.0f;
      m_holoMix = std::max(0.0f, 1.0f - ovEase);
      m_holoGlow = std::max(0.0f, 1.0f - triFade);
      m_bubbleOpacity = ovEase;
    }
    if (p >= 1.0f) {
      m_closeMode = CloseUpMode::Active;
      m_closeAlpha = 1.0f;
      m_holoMix = 0.0f;
      m_holoGlow = 0.0f;
      m_bubbleOpacity = 1.0f;
      ReleaseHoloTarget();
      if (m_workInPending && !m_voiceSpeaking) {
        m_workInPending = false;
        m_pendingReaction = BuildWorkInReaction();
      }
    }
  } else if (m_closeMode == CloseUpMode::ExitPre) {
    // 180ms LookEnd animation before hologram dematerialize (Spec Section 3.7).
    if (elapsed >= 180.0f) {
      m_closeMode = CloseUpMode::Exiting;
      m_holoPhaseStart = m_holoClock;
      m_holoPhaseSeed += 13.37f;
    }
  } else if (m_closeMode == CloseUpMode::Exiting) {
    (void)dtSec;
    const float exitDematMs = std::max(240.0f, totalMs * 0.42f);
    const float p = std::clamp(elapsed / exitDematMs, 0.0f, 1.0f);
    m_seatedAlpha = 0.0f;
    m_seatedHoloMix = 0.0f;
    m_seatedHoloGlow = 0.0f;
    m_holoMix = std::min(1.0f, p * 2.4f);
    m_holoGlow = std::sin(p * kPi);
    m_closeAlpha = p < 0.38f ? 1.0f : std::max(0.0f, 1.0f - (p - 0.38f) / 0.62f);
    m_bubbleOpacity = std::max(0.0f, 1.0f - p * 2.0f);
    if (p >= 1.0f) {
      if (m_room.skeleton && m_room.skeletonData && m_room.state) {
        if (m_framing.stageIdle.empty() || m_framing.stageIdle == "random") {
          m_idleAnim = PickIdleForTheme(m_isPlana, *m_room.skeletonData);
          ResolveTouchAnims(*m_room.skeletonData, m_idleAnim);
          ComputeCharFocus(*m_room.skeletonData, m_idleAnim);
          RollCompanionIdle(m_isPlana, *m_room.skeletonData, m_idleAnim);
        }
        ApplyRoomIdlePose();
      }
      m_holoPhaseSeed += 13.37f;
      m_closeMode = CloseUpMode::ReturnMat;
      m_holoPhaseStart = m_holoClock;
      m_closeAlpha = 0.0f;
      m_holoMix = 0.0f;
      m_holoGlow = 0.0f;
      m_seatedAlpha = 0.0f;
      m_seatedHoloMix = 1.0f;
      m_seatedHoloGlow = 1.0f;
      m_bubbleOpacity = 0.0f;
    }
  } else if (m_closeMode == CloseUpMode::ReturnMat) {
    const float retMatMs = std::max(280.0f, totalMs * 0.48f);
    const float p = std::clamp(elapsed / retMatMs, 0.0f, 1.0f);
    const float ease = 1.0f - (1.0f - p) * (1.0f - p);
    m_closeAlpha = 0.0f;
    m_seatedAlpha = std::min(1.0f, p * 2.2f);
    m_seatedHoloMix = std::max(0.0f, 1.0f - ease);
    m_seatedHoloGlow = std::sin(p * kPi);
    m_bubbleOpacity = ease;
    if (p >= 1.0f) {
      ResetCloseUp();
    }
  } else {
    m_bubbleOpacity = 1.0f;
  }
}

std::optional<ClassroomTalkReaction> ClassroomSceneD3D11::ConsumePendingReaction() {
  if (!m_pendingReaction.has_value()) return std::nullopt;
  auto out = std::move(m_pendingReaction);
  m_pendingReaction.reset();
  return out;
}

bool ClassroomSceneD3D11::ConsumeHideBubbleSignal() {
  if (!m_pendingHideBubble) return false;
  m_pendingHideBubble = false;
  return true;
}

bool ClassroomSceneD3D11::GetCloseUpScreenRect(float& x0, float& y0, float& x1, float& y1) const {
  if (!m_hasCloseScreenRect || m_closeMode == CloseUpMode::Idle ||
      m_closeMode == CloseUpMode::React || m_closeMode == CloseUpMode::Demat) {
    return false;
  }
  x0 = m_closeScreenX0;
  y0 = m_closeScreenY0;
  x1 = m_closeScreenX1;
  y1 = m_closeScreenY1;
  return true;
}

ClassroomHitboxRects ClassroomSceneD3D11::GetCloseUpHitboxes() const {
  ClassroomHitboxRects r{};
  float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
  if (!GetCloseUpScreenRect(x0, y0, x1, y1)) return r;
  const float rw = x1 - x0;
  const float rh = y1 - y0;
  r.valid = true;
  r.patX = x0 + m_framing.patX * rw;
  r.patY = y0 + m_framing.patY * rh;
  r.patW = m_framing.patW * rw;
  r.patH = m_framing.patH * rh;
  r.talkX = x0 + m_framing.talkX * rw;
  r.talkY = y0 + m_framing.talkY * rh;
  r.talkW = m_framing.talkW * rw;
  r.talkH = m_framing.talkH * rh;
  return r;
}

ClassroomBubbleAnchor ClassroomSceneD3D11::GetBubbleAnchor(
    float stageLeftPx,
    float stageRightPx,
    const std::string& activeSpeaker,
    const std::string& activeVoiceFile,
    float dpiScale) const {
  ClassroomBubbleAnchor out{};
  if (m_width == 0 || m_height == 0) return out;
  const float w = static_cast<float>(m_width);
  const float h = static_cast<float>(m_height);
  const float scale = std::max(0.5f, dpiScale);

  if (m_closeMode == CloseUpMode::Mat || m_closeMode == CloseUpMode::Active ||
      m_closeMode == CloseUpMode::ExitPre || m_closeMode == CloseUpMode::Exiting) {
    const float rawCx = m_hasCloseScreenRect ? (m_closeScreenX0 + m_closeScreenX1) * 0.5f
                                             : w * m_curAnchorX;
    const float rawCy = m_hasCloseScreenRect
                            ? m_closeScreenY0 + (m_closeScreenY1 - m_closeScreenY0) * 0.64f
                            : h * 0.68f;
    const float padX = 180.0f * scale;
    const float padY = 120.0f * scale;
    out.valid = true;
    out.isCloseUp = true;
    out.tailSide = BubbleTailSide::Top;
    out.x = std::clamp(rawCx, padX, std::max(padX, w - padX)) +
            m_framing.closeupBubbleX * scale;
    out.y = std::clamp(rawCy, padY, std::max(padY, h - padY)) +
            m_framing.closeupBubbleY * scale;
    return out;
  }

  if (m_roomCam.w > 1.0f && m_roomCam.h > 1.0f) {
    const std::string spk = activeSpeaker.empty() ? (m_isPlana ? "plana" : "arona")
                                                  : ToLowerAscii(activeSpeaker);
    const bool isDuo = m_hasDuoAnchors;
    const CharAnchor& target =
        isDuo ? (spk == "arona" ? m_charAnchorArona : m_charAnchorPlana) : m_charAnchorAll;
    const CharAnchor* other =
        isDuo ? &(spk == "arona" ? m_charAnchorPlana : m_charAnchorArona) : nullptr;

    const float sxLeft = ((target.leftX - m_roomCam.x) / m_roomCam.w) * w;
    const float sxRight = ((target.rightX - m_roomCam.x) / m_roomCam.w) * w;
    float syTorso = (1.0f - (target.torsoY - m_roomCam.y) / m_roomCam.h) * h;

    const ClassroomBubbleOffset* vCfg = nullptr;
    if (!activeVoiceFile.empty()) {
      const std::string voiceBase = fs::path(activeVoiceFile).filename().string();
      if (auto it = m_framing.classroomBubbles.find(voiceBase);
          it != m_framing.classroomBubbles.end()) {
        vCfg = &it->second;
      } else if (auto itLow = m_framing.classroomBubbles.find(ToLowerAscii(voiceBase));
                 itLow != m_framing.classroomBubbles.end()) {
        vCfg = &itLow->second;
      }
    }

    const float offX = (m_framing.stageBubbleX + (vCfg ? vCfg->x : 0.0f)) * scale;
    const float offY = (m_framing.stageBubbleY + (vCfg ? vCfg->y : 0.0f)) * scale;
    const std::string& effSide =
        (vCfg && (vCfg->side == "left" || vCfg->side == "right")) ? vCfg->side
                                                                  : m_framing.stageBubbleSide;

    const float sLeft = std::max(20.0f * scale, stageLeftPx);
    const float sRight = (stageRightPx > sLeft + 100.0f * scale)
                             ? stageRightPx
                             : std::max(sLeft + 120.0f * scale, w - 20.0f * scale);
    const float autoStageRight = std::min(sRight, w * 0.68f);
    const float spaceLeft = sxLeft - sLeft;
    const float spaceRight = autoStageRight - sxRight;
    bool placeRight = false;
    if (effSide == "right") {
      placeRight = true;
    } else if (effSide == "left") {
      placeRight = false;
    } else if (isDuo && other) {
      const bool preferRight = (target.x >= other->x);
      if (preferRight) {
        placeRight = (spaceRight >= 170.0f * scale) || (spaceRight >= spaceLeft);
        if (!placeRight) syTorso -= 44.0f * scale;
      } else {
        placeRight = (spaceLeft < 170.0f * scale) && (spaceRight > spaceLeft);
        if (placeRight) syTorso -= 44.0f * scale;
      }
    } else {
      placeRight = (spaceRight >= spaceLeft);
    }

    const float clampedLeft = std::clamp(sxLeft - 12.0f * scale, sLeft, sRight);
    const float clampedRight = std::clamp(sxRight + 12.0f * scale, sLeft, sRight);
    const float baseY = std::clamp(syTorso, 84.0f * scale, std::max(84.0f * scale, h - 80.0f * scale));

    out.valid = true;
    out.isCloseUp = false;
    out.tailSide = placeRight ? BubbleTailSide::Left : BubbleTailSide::Right;
    out.x = (placeRight ? clampedRight : clampedLeft) + offX;
    out.y = baseY + offY;
  }
  return out;
}

void ClassroomSceneD3D11::StartLookInteraction() {
  m_closePtrMode = ClosePointerMode::Look;
  if (m_closeup.state && m_closeup.skeletonData) {
    PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 1, "Look_01_A",
                          false);
    PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 2, "Look_01_M",
                          false);
  }
}

void ClassroomSceneD3D11::EndPatOrLookInteraction() {
  if (m_closeup.state && m_closeup.skeletonData) {
    if (m_closePtrMode == ClosePointerMode::Pat) {
      if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 1,
                                "PatEnd_01_A", false)) {
        m_closeup.state->addEmptyAnimation(1, 0.25f, 0.0f);
      } else {
        m_closeup.state->setEmptyAnimation(1, 0.20f);
      }
      if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 2,
                                "PatEnd_01_M", false)) {
        m_closeup.state->addEmptyAnimation(2, 0.25f, 0.0f);
      } else {
        m_closeup.state->setEmptyAnimation(2, 0.20f);
      }
    } else if (m_closePtrMode == ClosePointerMode::Look) {
      if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 1,
                                "LookEnd_01_A", false)) {
        m_closeup.state->addEmptyAnimation(1, 0.25f, 0.0f);
      } else {
        m_closeup.state->setEmptyAnimation(1, 0.20f);
      }
      if (PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 2,
                                "LookEnd_01_M", false)) {
        m_closeup.state->addEmptyAnimation(2, 0.25f, 0.0f);
      } else {
        m_closeup.state->setEmptyAnimation(2, 0.20f);
      }
    }
  }
  m_closePtrMode = ClosePointerMode::None;
  m_pendingHoldSec = 0.0f;
  m_pendingStartedInTalk = false;
}

std::optional<ClassroomTalkReaction> ClassroomSceneD3D11::OnPointerDown(float clientX,
                                                                        float clientY) {
  SetPointer(clientX, clientY, true);
  if (m_closeMode == CloseUpMode::Idle) {
    if (HitTestClassroomCharacter(clientX, clientY)) {
      return TriggerCloseUp();
    }
    return std::nullopt;
  }

  // Ignored while not active, speaking, in a close-up sequence, or awaiting workIn greeting.
  if (m_closeMode != CloseUpMode::Active || m_voiceSpeaking || m_workInPending ||
      !m_closeSeq.empty()) {
    return std::nullopt;
  }

  const auto hb = GetCloseUpHitboxes();
  m_ptrDownX = clientX;
  m_ptrDownY = clientY;
  m_ptrCurX = clientX;
  m_ptrCurY = clientY;

  if (hb.valid && PointInRect(clientX, clientY, hb.patX, hb.patY, hb.patW, hb.patH)) {
    m_closePtrMode = ClosePointerMode::Pat;
    if (m_closeup.state && m_closeup.skeletonData) {
      PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 1, "Pat_01_A",
                            true);
      PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 2, "Pat_01_M",
                            true);
    }
  } else {
    m_closePtrMode = ClosePointerMode::PendingHold;
    m_pendingHoldSec = 0.0f;
    m_pendingStartedInTalk =
        hb.valid && PointInRect(clientX, clientY, hb.talkX, hb.talkY, hb.talkW, hb.talkH);
  }
  return std::nullopt;
}

void ClassroomSceneD3D11::OnPointerMove(float clientX, float clientY) {
  SetPointer(clientX, clientY, true);
  if (m_closePtrMode == ClosePointerMode::PendingHold) {
    const float dx = clientX - m_ptrDownX;
    const float dy = clientY - m_ptrDownY;
    if ((dx * dx + dy * dy) >= (kLookDragPx * kLookDragPx)) {
      StartLookInteraction();
    }
  }
}

std::optional<ClassroomTalkReaction> ClassroomSceneD3D11::OnPointerUp(float clientX,
                                                                      float clientY) {
  SetPointer(clientX, clientY, true);
  if (m_closePtrMode == ClosePointerMode::PendingHold) {
    const bool fireTalk = m_pendingStartedInTalk && m_closeMode == CloseUpMode::Active &&
                          !m_voiceSpeaking && !m_workInPending && m_closeSeq.empty();
    m_closePtrMode = ClosePointerMode::None;
    m_pendingHoldSec = 0.0f;
    m_pendingStartedInTalk = false;
    if (fireTalk) {
      return TriggerCloseUpTalk();
    }
    return std::nullopt;
  }
  if (m_closePtrMode == ClosePointerMode::Pat || m_closePtrMode == ClosePointerMode::Look) {
    EndPatOrLookInteraction();
  }
  return std::nullopt;
}

void ClassroomSceneD3D11::CancelPointerInteraction() {
  if (m_closePtrMode == ClosePointerMode::Pat || m_closePtrMode == ClosePointerMode::Look) {
    EndPatOrLookInteraction();
  } else {
    m_closePtrMode = ClosePointerMode::None;
    m_pendingHoldSec = 0.0f;
    m_pendingStartedInTalk = false;
  }
  SetPointer(0.0f, 0.0f, false);
}

void ClassroomSceneD3D11::Update(float dtSec) {
  const float dt = std::clamp(dtSec, 0.0f, 0.1f);
  m_holoClock += dt;
  ComputeCamera(dt);

  if (m_closePtrMode == ClosePointerMode::PendingHold && m_closeMode == CloseUpMode::Active) {
    m_pendingHoldSec += dt;
    if (m_pendingHoldSec >= kLookHoldSec) {
      StartLookInteraction();
    }
  }

  const float animDt = dt * std::clamp(m_framing.stageTimeScale, 0.2f, 2.0f);
  if (m_room.skeleton && m_room.state) {
    m_room.skeleton->update(animDt);
    m_room.state->update(animDt);
    m_room.state->apply(*m_room.skeleton);
    m_room.skeleton->updateWorldTransform(spine::Physics_Update);
  }

  if (m_closeMode == CloseUpMode::Idle) {
    UpdateIdleVoiceScheduler(dt);
  } else if (m_closeMode != CloseUpMode::Active) {
    UpdateHologramState(dt);
  } else if (m_workInPending && !m_voiceSpeaking && !m_pendingReaction.has_value()) {
    // Exit voice finished after Mat completed; now play _spr workIn greeting!
    m_workInPending = false;
    m_pendingReaction = BuildWorkInReaction();
  } else if (!m_closeSeq.empty()) {
    m_closeSeqElapsedSec += dt;
    if (!m_pendingReaction.has_value() && !m_voiceSpeaking && m_closeSeqElapsedSec >= 0.15f) {
      ++m_closeSeqIdx;
      if (m_closeSeqIdx < m_closeSeq.size()) {
        auto nextRx = m_closeSeq[m_closeSeqIdx];
        if (!nextRx.expression.empty()) SetExpression(nextRx.expression);
        m_pendingReaction = std::move(nextRx);
        m_closeSeqElapsedSec = 0.0f;
      } else {
        m_closeSeq.clear();
        m_closeSeqIdx = 0;
      }
    }
  }

  if (m_closeup.skeleton && m_closeup.state && m_closeAlpha > 0.005f) {
    ComputeCloseUpCamera();
    // Reset Touch_Eye and Touch_Point to setup pose BEFORE state->apply so worldToLocal
    // offsets never accumulate across frames and launch the head off the neck.
    if (m_touchEyeBone) m_touchEyeBone->setToSetupPose();
    if (m_touchPointBone) m_touchPointBone->setToSetupPose();
    UpdateCloseUpExprReset(dt);
    UpdateCloseUpLipSync(dt);
    m_closeup.state->update(animDt);
    m_closeup.state->apply(*m_closeup.skeleton);
    m_closeup.skeleton->update(animDt);
    m_closeup.skeleton->updateWorldTransform(spine::Physics_None);
    UpdateCloseUpBoneTracking(dt);
    m_closeup.skeleton->updateWorldTransform(spine::Physics_Update);
    m_closeup.skeleton->getColor().a = m_closeAlpha;
  }
}

void ClassroomSceneD3D11::Draw(ID3D11DeviceContext* ctx, ID3D11RenderTargetView* rtv) {
  if (!ctx || !rtv || !m_room.skeleton) return;

  ctx->OMSetRenderTargets(1, &rtv, nullptr);
  D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
  ctx->RSSetViewports(1, &vp);

  if ((m_closeMode == CloseUpMode::Demat || m_closeMode == CloseUpMode::ReturnMat) &&
      !m_bgSlotNames.empty()) {
    // Exact drawOrder run-splitting for seamless desk/wall occlusion & companion altCol!
    DrawRoomDematSplit(ctx, rtv);
  } else {
    const bool hideSeated =
        !m_bgSlotNames.empty() &&
        (m_closeMode == CloseUpMode::Mat || m_closeMode == CloseUpMode::Active ||
         m_closeMode == CloseUpMode::ExitPre || m_closeMode == CloseUpMode::Exiting ||
         m_seatedAlpha <= 0.01f);
    DrawSkeletonFiltered(ctx, *m_room.skeleton, m_roomMvp, m_room.isPma,
                         hideSeated ? SlotFilter::BgOnly : SlotFilter::All);
  }

  if (m_closeup.skeleton && m_closeAlpha > 0.005f &&
      (m_closeMode == CloseUpMode::Mat || m_closeMode == CloseUpMode::Active ||
       m_closeMode == CloseUpMode::ExitPre || m_closeMode == CloseUpMode::Exiting)) {
    std::vector<SavedMouthSlot> savedMouth;
    float savedScaleX = 1.0f;
    ApplyCloseUpLipSyncOverride(savedMouth, savedScaleX);

    const float* col = m_isPlana ? kPlanaHoloColor : kAronaHoloColor;
    DrawSkeletonWithHolo(ctx, rtv, *m_closeup.skeleton, m_closeMvp, m_closeCam, m_closeup.isPma,
                         SlotFilter::All, col, m_holoMix, m_holoGlow, m_closeAlpha);

    RestoreCloseUpLipSyncOverride(savedMouth, savedScaleX);
  }

  ID3D11ShaderResourceView* nullSrv = nullptr;
  ctx->PSSetShaderResources(0, 1, &nullSrv);
}

ClassroomTalkReaction ClassroomSceneD3D11::BuildExitReaction() {
  const auto prof = ResolveIdleVoiceProfile(m_isPlana, m_idleAnim, m_companionAnim);
  if (!prof.exitPool.empty()) {
    std::uniform_int_distribution<size_t> dist(0, prof.exitPool.size() - 1);
    auto rx = BuildClassroomVoiceReaction(prof.exitPool[dist(m_rng)], false);
    rx.durationSec = 1.4f;
    return rx;
  }
  ClassroomTalkReaction rx;
  rx.speaker = m_isPlana ? "Plana" : "Arona";
  rx.subtitle = m_isPlana ? "Oh!" : "Eh?";
  rx.durationSec = 1.4f;
  return rx;
}

ClassroomTalkReaction ClassroomSceneD3D11::StartCloseUpSequence(
    std::vector<ClassroomTalkReaction> steps) {
  m_closeSeq.clear();
  m_closeSeqIdx = 0;
  m_closeSeqElapsedSec = 0.0f;
  if (steps.empty()) {
    ClassroomTalkReaction empty;
    empty.speaker = m_isPlana ? "Plana" : "Arona";
    return empty;
  }
  if (!steps[0].expression.empty()) {
    SetExpression(steps[0].expression);
  }
  ClassroomTalkReaction first = steps[0];
  if (steps.size() > 1) {
    m_closeSeq = std::move(steps);
  }
  return first;
}

ClassroomTalkReaction ClassroomSceneD3D11::BuildWorkInReaction() {
  const fs::path voiceDir = m_assetsDir / L"voice" / (m_isPlana ? L"plana" : L"arona");
  std::error_code ec;

  if (!m_framing.workIns.empty()) {
    // Group sequential entries sharing a non-empty .group (e.g. Plana 1_1 -> 1_2).
    std::vector<std::vector<const ClassroomVoiceEntry*>> groups;
    std::unordered_map<std::string, size_t> groupIdx;
    for (const auto& w : m_framing.workIns) {
      if (!w.group.empty()) {
        auto it = groupIdx.find(w.group);
        if (it == groupIdx.end()) {
          groupIdx[w.group] = groups.size();
          groups.push_back({&w});
        } else {
          groups[it->second].push_back(&w);
        }
      } else {
        groups.push_back({&w});
      }
    }
    if (!groups.empty()) {
      std::uniform_int_distribution<size_t> dist(0, groups.size() - 1);
      const auto& chosen = groups[dist(m_rng)];
      std::vector<ClassroomTalkReaction> steps;
      for (size_t i = 0; i < chosen.size(); ++i) {
        const auto* e = chosen[i];
        ClassroomTalkReaction rx;
        rx.speaker = m_isPlana ? "Plana" : "Arona";
        rx.durationSec = 3.4f;
        rx.isCloseUpTalk = true;
        rx.clearExprAfter = (i + 1 == chosen.size());
        rx.subtitle = e->text;
        rx.expression = e->expression;
        if (!e->voice.empty()) {
          rx.voiceFilename = e->voice;
          const fs::path cand = voiceDir / fs::path(e->voice);
          if (fs::is_regular_file(cand, ec)) rx.voiceFile = cand;
        }
        steps.push_back(std::move(rx));
      }
      return StartCloseUpSequence(std::move(steps));
    }
  }

  const WorkInGroupSpec* table = m_isPlana ? kPlanaWorkIn : kAronaWorkIn;
  const size_t count = m_isPlana ? std::size(kPlanaWorkIn) : std::size(kAronaWorkIn);
  std::uniform_int_distribution<size_t> dist(0, count - 1);
  const WorkInGroupSpec& group = table[dist(m_rng)];

  auto makeStep = [&](const WorkInStepSpec& s, bool isLast) {
    ClassroomTalkReaction rx;
    rx.speaker = m_isPlana ? "Plana" : "Arona";
    rx.durationSec = 3.4f;
    rx.isCloseUpTalk = true;
    rx.clearExprAfter = isLast;
    if (s.subtitle) rx.subtitle = s.subtitle;
    if (s.expression) rx.expression = s.expression;
    if (s.voiceFile) {
      rx.voiceFilename = s.voiceFile;
      const fs::path cand = voiceDir / fs::path(s.voiceFile);
      if (fs::is_regular_file(cand, ec)) rx.voiceFile = cand;
    }
    return rx;
  };

  std::vector<ClassroomTalkReaction> steps;
  const bool hasSecond = (group.second.voiceFile != nullptr);
  steps.push_back(makeStep(group.first, !hasSecond));
  if (hasSecond) {
    steps.push_back(makeStep(group.second, true));
  }
  return StartCloseUpSequence(std::move(steps));
}

ClassroomTalkReaction ClassroomSceneD3D11::TriggerCloseUp() {
  if (m_closeMode != CloseUpMode::Idle && m_closeMode != CloseUpMode::Exiting) {
    return TriggerCloseUpTalk();
  }

  CancelIdleVoiceScheduler();

  // Beat 1: React — play classroom touch anims (primary tracks 2/3, companion tracks 5/6)
  // Do NOT call EnsureCloseUpLoaded() synchronously here; let React render visibly first,
  // then load _spr at the Demat->Mat boundary!
  if (m_room.state && m_room.skeletonData) {
    auto playTouch = [&](size_t track, const std::string& anim) {
      if (spine::TrackEntry* te =
              PlayAnimationIfExists(m_room.state.get(), m_room.skeletonData.get(), track, anim,
                                    false)) {
        te->setMixDuration(0.10f);
        m_room.state->addEmptyAnimation(track, 0.25f, 0.0f);
      }
    };
    playTouch(2, m_touchAAnim);
    playTouch(3, m_touchMAnim);
    playTouch(5, m_compTouchAAnim);
    playTouch(6, m_compTouchMAnim);
  }

  m_seatedAlpha = 1.0f;
  m_seatedHoloMix = 0.0f;
  m_seatedHoloGlow = 0.0f;
  m_closeAlpha = 0.0f;
  m_holoMix = 0.0f;
  m_holoGlow = 0.0f;
  m_bubbleOpacity = 1.0f;
  m_workInPending = true;
  m_closeMode = CloseUpMode::React;
  m_holoPhaseStart = m_holoClock;
  m_holoPhaseSeed += 11.73f;
  return BuildExitReaction();
}

void ClassroomSceneD3D11::DismissCloseUp() {
  if (m_closeMode == CloseUpMode::Idle) return;
  if (m_closeMode == CloseUpMode::React || m_closeMode == CloseUpMode::Demat) {
    ResetCloseUp();
    return;
  }
  if (m_closeMode == CloseUpMode::ExitPre || m_closeMode == CloseUpMode::Exiting ||
      m_closeMode == CloseUpMode::ReturnMat) return;

  m_closePtrMode = ClosePointerMode::None;
  m_voiceSpeaking = false;
  m_workInPending = false;
  if (m_closeup.state && m_closeup.skeletonData) {
    PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 1, "LookEnd_01_A",
                          false);
    PlayAnimationIfExists(m_closeup.state.get(), m_closeup.skeletonData.get(), 2, "LookEnd_01_M",
                          false);
    m_closeup.state->setEmptyAnimation(3, 0.22f);
  }
  m_activeExpr.clear();
  m_closeMode = CloseUpMode::ExitPre;
  m_holoPhaseStart = m_holoClock;
}

bool ClassroomSceneD3D11::HitTestClassroomCharacter(float clientX, float clientY) const {
  if (!m_room.skeleton || m_width == 0 || m_height == 0) return false;
  if (m_bgSlotNames.empty()) return true;

  const float nx = clientX / static_cast<float>(m_width);
  const float ny = 1.0f - (clientY / static_cast<float>(m_height));
  const float wx = m_roomCam.x + nx * m_roomCam.w;
  const float wy = m_roomCam.y + ny * m_roomCam.h;

  constexpr float kPad = 10.0f;
  auto& drawOrder = m_room.skeleton->getDrawOrder();
  std::vector<float> verts;

  for (int i = static_cast<int>(drawOrder.size()) - 1; i >= 0; --i) {
    spine::Slot* slot = drawOrder[static_cast<size_t>(i)];
    if (!slot || slot->getColor().a <= 0.01f) continue;
    const std::string slotName = slot->getData().getName().buffer();
    if (m_bgSlotNames.contains(slotName)) continue;

    spine::Attachment* att = slot->getAttachment();
    if (!att) continue;

    if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
      auto* mesh = static_cast<spine::MeshAttachment*>(att);
      const size_t len = mesh->getWorldVerticesLength();
      if (len < 6) continue;
      verts.resize(len);
      mesh->computeWorldVertices(*slot, 0, len, verts.data(), 0, 2);

      float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
      for (size_t v = 0; v < len; v += 2) {
        minX = std::min(minX, verts[v]);
        maxX = std::max(maxX, verts[v]);
        minY = std::min(minY, verts[v + 1]);
        maxY = std::max(maxY, verts[v + 1]);
      }
      if (wx < minX - kPad || wx > maxX + kPad || wy < minY - kPad || wy > maxY + kPad) continue;

      auto& tris = mesh->getTriangles();
      if (tris.size() >= 3) {
        for (size_t t = 0; t + 2 < tris.size(); t += 3) {
          const size_t i0 = static_cast<size_t>(tris[t]) * 2;
          const size_t i1 = static_cast<size_t>(tris[t + 1]) * 2;
          const size_t i2 = static_cast<size_t>(tris[t + 2]) * 2;
          if (i0 + 1 < len && i1 + 1 < len && i2 + 1 < len &&
              PointInTriangle(wx, wy, verts[i0], verts[i0 + 1], verts[i1], verts[i1 + 1],
                              verts[i2], verts[i2 + 1])) {
            return true;
          }
        }
      } else {
        return true;
      }
    } else if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
      auto* reg = static_cast<spine::RegionAttachment*>(att);
      verts.resize(8);
      reg->computeWorldVertices(*slot, verts.data(), 0, 2);
      if (PointInTriangle(wx, wy, verts[0], verts[1], verts[2], verts[3], verts[4], verts[5]) ||
          PointInTriangle(wx, wy, verts[0], verts[1], verts[4], verts[5], verts[6], verts[7])) {
        return true;
      }
    }
  }
  return false;
}

ClassroomTalkReaction ClassroomSceneD3D11::TriggerCloseUpTalk() {
  // Strictly sequential numbered order matching StudioUiHtml.h:L5428-L5434 (never random!).
  const fs::path voiceDir = m_assetsDir / L"voice" / (m_isPlana ? L"plana" : L"arona");
  std::error_code ec;
  size_t& cursor = m_isPlana ? m_closeTalkCursorPlana : m_closeTalkCursorArona;

  std::string v1, v2, sub, expr;
  if (!m_framing.talks.empty()) {
    const auto& spec = m_framing.talks[cursor++ % m_framing.talks.size()];
    v1 = spec.voice;
    v2 = spec.voiceNext;
    sub = spec.text;
    expr = spec.expression;
  } else {
    const CloseTalkSpec* table = m_isPlana ? kPlanaCloseTalks : kAronaCloseTalks;
    const size_t count = m_isPlana ? std::size(kPlanaCloseTalks) : std::size(kAronaCloseTalks);
    const CloseTalkSpec& spec = table[cursor++ % count];
    if (spec.voiceFile) v1 = spec.voiceFile;
    if (spec.voiceNext) v2 = spec.voiceNext;
    if (spec.subtitle) sub = spec.subtitle;
    if (spec.expression) expr = spec.expression;
  }

  const bool hasNext = !v2.empty();
  ClassroomTalkReaction step1;
  step1.speaker = m_isPlana ? "Plana" : "Arona";
  step1.durationSec = 3.4f;
  step1.isCloseUpTalk = true;
  step1.clearExprAfter = !hasNext;
  step1.subtitle = sub;
  step1.expression = expr;
  if (!v1.empty()) {
    step1.voiceFilename = v1;
    const fs::path cand = voiceDir / fs::path(v1);
    if (fs::is_regular_file(cand, ec)) step1.voiceFile = cand;
  }

  std::vector<ClassroomTalkReaction> steps;
  steps.push_back(std::move(step1));
  if (hasNext) {
    ClassroomTalkReaction step2;
    step2.speaker = m_isPlana ? "Plana" : "Arona";
    step2.durationSec = 2.6f;
    step2.isCloseUpTalk = true;
    step2.clearExprAfter = true;
    step2.subtitle = sub;
    step2.voiceFilename = v2;
    const fs::path cand2 = voiceDir / fs::path(v2);
    if (fs::is_regular_file(cand2, ec)) step2.voiceFile = cand2;
    steps.push_back(std::move(step2));
  }
  return StartCloseUpSequence(std::move(steps));
}

ClassroomTalkReaction ClassroomSceneD3D11::TriggerTalk() {
  if (m_closeMode == CloseUpMode::Active) {
    return TriggerCloseUpTalk();
  }

  if (m_room.state && m_room.skeletonData) {
    if (PlayAnimationIfExists(m_room.state.get(), m_room.skeletonData.get(), 2, m_touchAAnim,
                              false)) {
      m_room.state->addEmptyAnimation(2, 0.25f, 0.0f);
    }
    if (PlayAnimationIfExists(m_room.state.get(), m_room.skeletonData.get(), 3, m_touchMAnim,
                              false)) {
      m_room.state->addEmptyAnimation(3, 0.25f, 0.0f);
    }
  }

  const auto prof = ResolveIdleVoiceProfile(m_isPlana, m_idleAnim, m_companionAnim);
  const auto& pool = !prof.talkPool.empty() ? prof.talkPool : prof.inPool;
  if (!pool.empty()) {
    size_t& cursor = m_isPlana ? m_talkCursorPlana : m_talkCursorArona;
    const auto& seq = pool[cursor++ % pool.size()];
    if (!seq.empty()) {
      return BuildClassroomVoiceReaction(seq[0], false);
    }
  }
  return TriggerCloseUpTalk();
}

std::filesystem::path ClassroomSceneD3D11::PickDefaultBgm() const {
  std::error_code ec;
  const fs::path bgmDir = m_assetsDir / L"bgm";
  const wchar_t* preferred[] = {
      L"Track_34_Nor_Aoharu.ogg",
      L"Sound_Archive_Concert_Aoharu.ogg",
      L"Track_152_Mitsukiyo_Aoharu_Band_Arrange.ogg",
      L"Track_59_Nor_RE_Aoharu.ogg",
      L"Sound_Archive_Orchestra_Aoharu.ogg",
  };
  for (const wchar_t* name : preferred) {
    const fs::path p = bgmDir / name;
    if (fs::is_regular_file(p, ec)) return p;
  }
  return {};
}

std::filesystem::path ClassroomSceneD3D11::ResolveBgmTrack(const std::string& trackId) const {
  std::error_code ec;
  const fs::path bgmDir = m_assetsDir / L"bgm";
  const wchar_t* fileName = nullptr;
  if (trackId == "aoharu") {
    fileName = L"Track_34_Nor_Aoharu.ogg";
  } else if (trackId == "aoharu_concert") {
    fileName = L"Sound_Archive_Concert_Aoharu.ogg";
  } else if (trackId == "aoharu_band") {
    fileName = L"Track_152_Mitsukiyo_Aoharu_Band_Arrange.ogg";
  } else if (trackId == "re_aoharu") {
    fileName = L"Track_59_Nor_RE_Aoharu.ogg";
  } else if (trackId == "aoharu_orchestra") {
    fileName = L"Sound_Archive_Orchestra_Aoharu.ogg";
  }
  if (fileName) {
    const fs::path p = bgmDir / fileName;
    if (fs::is_regular_file(p, ec) && !ec) return p;
  }
  return PickDefaultBgm();
}

std::string ClassroomSceneD3D11::StatusSummary() const {
  std::string s = m_isPlana ? "Plana(nighttime)" : "Arona(daytime)";
  s += " room=" + std::string(IsLoaded() ? "ok" : "missing");
  if (!m_idleAnim.empty()) s += " idle=" + m_idleAnim;
  if (!m_companionAnim.empty()) s += " comp=" + m_companionAnim;
  if (!m_touchAAnim.empty()) s += " touchA=" + m_touchAAnim;
  if (!m_touchMAnim.empty()) s += " touchM=" + m_touchMAnim;
  s += " bgSlots=" + std::to_string(m_bgSlotNames.size());
  return s;
}

}  // namespace ba
