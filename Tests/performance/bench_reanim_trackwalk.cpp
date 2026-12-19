// Standalone update-layout comparison: 250 animations x 30 tracks.
// The production structure benchmark covers authored drawing intervals.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <bit>
#include <vector>
#include <array>

using Clock = std::chrono::steady_clock;
static const int N_ITER = 2000;
static const int REANIMS = 250;
static const int TRACKS = 30;
static const int TOTAL = REANIMS * TRACKS;  // 7500

static volatile uint64_t gSink;

// Use the current 88-byte stride for the synthetic AoS.
struct AoSTrack
{
    int64_t mBlendCounter;
    int64_t mBlendTime;
    char mBlendTransform[32];
    float mShakeOverride;
    float mShakeX, mShakeY;
    int32_t mAttachmentID;
    char mCold[24];
};
static_assert(sizeof(AoSTrack) == 88);
static AoSTrack gAoS[REANIMS][TRACKS];

// ── V1：三段（更新扫描段交错结构）──
struct HotScan { int32_t mCounter; int32_t mAttach; float mShake; };
struct ColdTrack { float mShakeX, mShakeY; int32_t mBlendTime; char mBlendTransform[44];
                   char mPad[40]; };  // 96B 近似
static_assert(sizeof(ColdTrack) == 96);
static HotScan gHot1[REANIMS][TRACKS];
static ColdTrack gCold1[REANIMS][TRACKS];

// ── V2：五段（更新段三字段各自成数组）──
static int32_t gCounter2[REANIMS][TRACKS];
static int32_t gAttach2[REANIMS][TRACKS];
static float gShake2[REANIMS][TRACKS];
static ColdTrack gCold2[REANIMS][TRACKS];

// ── 掩码（叠在 V1 布局之上测）──
static uint64_t gActiveMask[REANIMS];       // blend|shake|attach

__declspec(noinline) void AttachUpdateSink(int) { }
__declspec(noinline) float ShakeRandSink() { return 1.0f; }

template <typename F>
static double Measure(F&& fn)
{
    double best = 1e9;
    for (int round = 0; round < 5; round++)
    {
        uint64_t acc = 0;
        auto t0 = Clock::now();
        for (int n = 0; n < N_ITER; n++)
            acc += fn();
        auto t1 = Clock::now();
        gSink ^= acc;
        best = std::min(best, std::chrono::duration<double, std::nano>(t1 - t0).count() / N_ITER);
    }
    return best;
}

static void SeedStates(double activeFrac)
{
    std::memset(gAoS, 0, sizeof(gAoS));
    std::memset(gHot1, 0, sizeof(gHot1));
    std::memset(gCounter2, 0, sizeof(gCounter2));
    std::memset(gAttach2, 0, sizeof(gAttach2));
    std::memset(gShake2, 0, sizeof(gShake2));
    std::memset(gActiveMask, 0, sizeof(gActiveMask));
    for (int r = 0; r < REANIMS; r++)
    {
        for (int t = 0; t < TRACKS; t++)
        {
            bool active = (activeFrac > 0) && ((r * 31 + t * 7) % 1000) < (int)(activeFrac * 1000);
            if (active)  // 常驻活动 = attach（blend 瞬态会在测量中耗尽，略）
            {
                gAoS[r][t].mAttachmentID = 0x10000 | t;
                gHot1[r][t] = { 0, 0x10000 | t, 0.0f };
                gAttach2[r][t] = 0x10000 | t;
                gActiveMask[r] |= 1ull << t;
            }
        }
    }
}

int main()
{
    printf("reanim track walk bench: %d reanims x %d tracks = %d slots, per-pass:\n",
        REANIMS, TRACKS, TOTAL);

    for (double frac : {0.0, 0.05})
    {
        SeedStates(frac);
        printf("-- update scan (active=%.0f%%) --\n",frac * 100);

        const double nsAoS = Measure([&]{
            uint64_t hit = 0;
            for (int r = 0; r < REANIMS; r++)
                for (int t = 0; t < TRACKS; t++)
                {
                    AoSTrack& a = gAoS[r][t];
                    if (a.mBlendCounter > 0) { a.mBlendCounter--; hit++; }
                    if (a.mShakeOverride != 0.0f) { a.mShakeX = ShakeRandSink(); hit++; }
                    if (a.mAttachmentID != 0) { AttachUpdateSink(a.mAttachmentID); hit++; }
                }
            return hit;
        });

        const double nsV1 = Measure([&]{
            uint64_t hit = 0;
            for (int r = 0; r < REANIMS; r++)
                for (int t = 0; t < TRACKS; t++)
                {
                    HotScan& h = gHot1[r][t];
                    if (h.mCounter > 0) { h.mCounter--; hit++; }
                    if (h.mShake != 0.0f) { gCold1[r][t].mShakeX = ShakeRandSink(); hit++; }
                    if (h.mAttach != 0) { AttachUpdateSink(h.mAttach); hit++; }
                }
            return hit;
        });

        const double nsV2 = Measure([&]{
            uint64_t hit = 0;
            for (int r = 0; r < REANIMS; r++)
                for (int t = 0; t < TRACKS; t++)
                {
                    if (gCounter2[r][t] > 0) { gCounter2[r][t]--; hit++; }
                    if (gShake2[r][t] != 0.0f) { gCold2[r][t].mShakeX = ShakeRandSink(); hit++; }
                    if (gAttach2[r][t] != 0) { AttachUpdateSink(gAttach2[r][t]); hit++; }
                }
            return hit;
        });

        const double nsMask = Measure([&]{
            uint64_t hit = 0;
            for (int r = 0; r < REANIMS; r++)
            {
                uint64_t m = gActiveMask[r];
                while (m)
                {
                    const unsigned t = (unsigned)std::countr_zero(m);
                    m &= m - 1;
                    HotScan& h = gHot1[r][t];
                    if (h.mCounter > 0) { h.mCounter--; hit++; }
                    if (h.mShake != 0.0f) { gCold1[r][t].mShakeX = ShakeRandSink(); hit++; }
                    if (h.mAttach != 0) { AttachUpdateSink(h.mAttach); hit++; }
                }
            }
            return hit;
        });

        printf("  V0 AoS 88B stride : %8.0f ns/pass\n", nsAoS);
        printf("  V1 hot 12B inter   : %8.0f ns/pass (%.0f%%)\n", nsV1, nsV1 / nsAoS * 100);
        printf("  V2 3 separate u32  : %8.0f ns/pass (%.0f%%)\n", nsV2, nsV2 / nsAoS * 100);
        printf("  mask skip (V1 base): %8.0f ns/pass (%.0f%%)\n", nsMask, nsMask / nsAoS * 100);
    }
    printf("sink=%llu\n", (unsigned long long)gSink);
    return 0;
}
