"""Compile production zombie status deadline/age math against deterministic clocks."""
import sys as _pvz_sys
from pathlib import Path as _PvzPath
_pvz_sys.path.insert(0, str((_PvzPath(__file__).resolve().parent / '..').resolve()))
from workspace_paths import workspace_path
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


def definition(source, name):
    start = source.index(name)
    opening = source.index("{", start)
    depth, end = 1, opening + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


class ZombieStatusClockTests(unittest.TestCase):
    def test_production_deadlines(self):
        production = (ROOT / "pvzPerf/Lawn/Zombie.cpp").read_text(encoding="utf-8")
        expiry_start = production.index("    if (view.mIceTrapEndTimeNs != 0")
        expiry_end = production.index("    if (view.mZombiePhase ==", expiry_start)
        step_start = production.index("struct ZombieStep\n")
        step_end = production.index("    bool Advance(ZombieUpdate", step_start)
        source = r'''
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include "misc/SimulationTime.h"
namespace FoleyType { constexpr int FOLEY_FROZEN = 1; }
namespace ParticleEffect { constexpr int PARTICLE_ICE_TRAP_RELEASE = 1; }
struct Clock { std::int64_t mVisualTimeNs = 0; };
struct Board {
    unsigned long long mLevelTimeNs = 0;
    int mTimeStopCounter = 0;
};
namespace Lawn {
    int sounds = 0;
    void PlayFoley(int) { ++sounds; }
}
class Zombie {
public:
    Board* mBoard;
    bool onboard = true, mYuckyFace = false;
    std::int64_t mShotFlashEndTimeNs = 0;
    struct Shield { std::int64_t flashEndNs = 0, recoilEndNs = 0; } shield;
    Zombie& Visuals() { return *this; }
    const Zombie& Visuals() const { return *this; }
    std::int64_t mFadeEndTimeNs = -1, mYuckyFaceStartTimeNs = 0;
    std::int64_t mChilledEndTimeNs = 0, mButteredEndTimeNs = 0, mIceTrapEndTimeNs = 0;
    int animationUpdates = 0, iceReleases = 0, butterReleases = 0, particles = 0;
    bool IsOnBoard() { return onboard; }
    bool CanBeChilled() { return true; }
    void UpdateAnimSpeed(std::int64_t) { ++animationUpdates; }
    void RemoveIceTrap(std::int64_t) { ++iceReleases; }
    void RemoveButter(std::int64_t) { ++butterReleases; }
    void AddAttachedParticle(std::int64_t,int,int,int) { ++particles; }
    Sexy::Deadline mGroanCounter{}, mPhaseCounter{};
    void RebaseActions(std::int64_t from, std::int64_t to) { mPhaseCounter.Rebase(from, to); }
    void SetImmobilization(std::int64_t base, std::int64_t iceEnd, std::int64_t butterEnd);
    std::int64_t ImmobilizedUntil(std::int64_t now) const;
    bool IsImmobilizied(std::int64_t ownerNowNs);
    bool IsImmobilized(std::int64_t now) const;
    void ApplyChill(std::int64_t ownerNowNs, bool);
    void Expire(std::int64_t ownerNowNs);
};
'''
        source += definition(production, "bool ZombieAgeCrossedPeriod(") + "\n"
        source += definition(production, "bool ZombieAgeCrossedPoint(") + "\n"
        header = (ROOT / "pvzPerf/Lawn/Zombie.h").read_text(encoding="utf-8")
        until = definition(header, "std::int64_t ImmobilizedUntil(")
        source += until.replace("ImmobilizedUntil(", "Zombie::ImmobilizedUntil(", 1) + "\n"
        source += definition(production, "void Zombie::SetImmobilization(") + "\n"
        source += definition(production, "bool ZombieVisuals::IsImmobilized(").replace("ZombieVisuals::", "Zombie::") + "\n"
        source += definition(production, "bool Zombie::IsImmobilizied(") + "\n"
        source += definition(production, "void Zombie::ApplyChill(") + "\n"
        source += "void Zombie::Expire(std::int64_t ownerNowNs) { auto& zombie = *this; auto& view = Visuals(); const auto aStatusNowNs = ownerNowNs;\n"
        source += production[expiry_start:expiry_end] + "}\n"
        source += "struct ZombieUpdate { Zombie& zombie; Zombie& view; };\n"
        source += production[step_start:step_end] + "};\n"
        source += r'''
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }
int main() {
    Clock clock; Board board;
    board.mLevelTimeNs = 50'000'000'000;
    Zombie z; z.mBoard=&board;
    z.ApplyChill(static_cast<std::int64_t>(board.mLevelTimeNs), false);
    Require(z.mChilledEndTimeNs == 60'000'000'000 && Lawn::sounds == 1, "chill did not bind to level time");
    board.mLevelTimeNs += 3'000'000'000;
    z.ApplyChill(static_cast<std::int64_t>(board.mLevelTimeNs), true);
    Require(z.mChilledEndTimeNs == 73'000'000'000 && Lawn::sounds == 1, "chill extension/sound edge changed");
    z.mIceTrapEndTimeNs = board.mLevelTimeNs + 7;
    z.mButteredEndTimeNs = board.mLevelTimeNs + 13;
    Require(z.IsImmobilizied(static_cast<std::int64_t>(board.mLevelTimeNs)), "active immobilization missing");
    board.mLevelTimeNs += 20;
    z.Expire(static_cast<std::int64_t>(board.mLevelTimeNs)); z.Expire(static_cast<std::int64_t>(board.mLevelTimeNs));
    Require(z.mIceTrapEndTimeNs == 0 && z.mButteredEndTimeNs == 0 &&
        z.iceReleases == 1 && z.butterReleases == 1 && z.particles == 1,
        "skipped deadline did not consume expiry exactly once");
    Require(!z.IsImmobilizied(static_cast<std::int64_t>(board.mLevelTimeNs)), "expired immobilization remained active");
    z.mShotFlashEndTimeNs = board.mLevelTimeNs - 6'000'000'000;
    const auto hungerRemaining = z.mShotFlashEndTimeNs - std::int64_t(board.mLevelTimeNs);
    z.mYuckyFace=true; z.mYuckyFaceStartTimeNs=10;
    auto step = [&](std::uint64_t delta) {
        return ZombieStep{static_cast<std::int64_t>(board.mLevelTimeNs), 0, 0, delta};
    };
    using Activity = ZombieStep::Activity;
    step(10'000'000).PauseSkippedClocks({z, z}, Activity::Paused);
    Require(z.mShotFlashEndTimeNs - std::int64_t(board.mLevelTimeNs) == hungerRemaining + 10'000'000 &&
        z.mYuckyFaceStartTimeNs == 10+10'000'000, "conditional pause did not shift signed hit/face origins");
    const auto frozen=z.mShotFlashEndTimeNs;
    step(0).PauseSkippedClocks({z, z}, Activity::Paused);
    Require(z.mShotFlashEndTimeNs == frozen && z.mYuckyFaceStartTimeNs == 10+10'000'000,
        "zero owner delta shifted paused origins anyway");
    z.mChilledEndTimeNs=board.mLevelTimeNs+100'000'000;
    const auto chillDeadline=z.mChilledEndTimeNs;
    step(10'000'000).PauseSkippedClocks({z, z}, Activity::Playing);
    Require(z.mShotFlashEndTimeNs == frozen && z.mChilledEndTimeNs == chillDeadline &&
        z.mYuckyFaceStartTimeNs == 10+10'000'000,
        "active status update incorrectly shifted its deadlines");
    step(37'192'835).PauseSkippedClocks({z, z}, Activity::Paused);
    Require(z.mChilledEndTimeNs == chillDeadline+37'192'835 &&
        z.mShotFlashEndTimeNs == frozen+37'192'835 &&
        z.mYuckyFaceStartTimeNs == 10+10'000'000+37'192'835,
        "skipped status update did not consume its explicit owner delta");
    const auto faceOrigin = z.mYuckyFaceStartTimeNs;
    const auto lastHit = z.mShotFlashEndTimeNs;
    const auto chilling = z.mChilledEndTimeNs;
    step(4'000'001).PauseSkippedClocks({z, z}, Activity::AnimationOnly);
    Require(z.mChilledEndTimeNs == chilling + 4'000'001 && z.mYuckyFaceStartTimeNs == faceOrigin &&
        z.mShotFlashEndTimeNs == lastHit, "animation-only update paused a visible effect");
    step(2'000'003).PauseSkippedClocks({z, z}, Activity::Death);
    Require(z.mChilledEndTimeNs == chilling + 6'000'004 && z.mYuckyFaceStartTimeNs == faceOrigin + 2'000'003 &&
        z.mShotFlashEndTimeNs == lastHit, "death state advanced the skipped face clock");
    z.onboard=false; clock.mVisualTimeNs=100'000'000'000;
    z.mChilledEndTimeNs=0; z.ApplyChill(clock.mVisualTimeNs, false);
    Require(z.mChilledEndTimeNs==110'000'000'000, "preview status used frozen battle time");
    Require(ZombieAgeCrossedPeriod(1'000'000'001,5,1'000'000'000) &&
        !ZombieAgeCrossedPeriod(1'000'000'002,1,1'000'000'000), "age period crossing repeated or skipped");
    Require(ZombieAgeCrossedPoint(700'000'001,5,700'000'000) &&
        !ZombieAgeCrossedPoint(700'000'002,1,700'000'000), "face event crossing repeated or skipped");
}
'''
        toolset = workspace_path('vcToolset')
        vcvars = toolset.parents[2] / "Auxiliary/Build/vcvars64.bat"
        if not vcvars.exists():
            vcvars=workspace_path('vs', 'VC/Auxiliary/Build/vcvars64.bat')
        if not vcvars.exists(): self.skipTest("MSVC is required")
        with tempfile.TemporaryDirectory(prefix="pvz-zombie-status-") as temp:
            src=Path(temp)/"status.cpp";exe=Path(temp)/"status.exe";src.write_text(source,encoding="utf-8")
            build=(f'call "{vcvars}" >nul && set "INCLUDE={toolset}/include;!INCLUDE!" && '
                f'set "LIB={toolset}/lib/x64;!LIB!" && "{toolset}/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++20 '
                f'/I"{ROOT}/pvzPerf/SexyAppFramework" "{src}" /Fo"{temp}/status.obj" /Fe"{exe}"')
            cmd=f'"{os.environ.get("COMSPEC","cmd.exe")}" /d /v:on /s /c "{build}"'
            # MSVC can leave a compiler service running in its working directory.
            subprocess.run(cmd, cwd=ROOT, check=True)
            subprocess.run([str(exe)], cwd=ROOT, check=True)


if __name__ == "__main__": unittest.main()
