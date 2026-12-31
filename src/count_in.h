#pragma once
// count_in.h (v2.10.1): what the MPC's transport position really says. Pure arithmetic, tested in tests/link_test.cpp.
// Read in MPC 3.10.1.12: "playing" includes the count-in, in which the position is negative: -1 bar .. 0. The MPC handles it as an UNSIGNED 64-bit
// number of samples. Loop off: about 1e14 beats come out. Loop on: at or past the loop's end it becomes start + (position - end) % length, so
// (2^64 - what is left of the count-in) lands on some ordinary place in the loop, and moves on from there like any other position. At the real
// start it jumps to 0. (2.10.0 only knew the first case, and took that jump for the end of a loop.)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include "mpc_vst2_abi.h"
namespace ci {
inline bool usable(double ppq) { return ppq > -1e-6 && ppq < 1e9; }
struct Pos { double ppq = 0, cs = 0, ce = 0; bool loop = false; double bar = -1, len = 0; };   // bar: where the bar began (len 0: not known)
inline Pos pos(const VstTimeInfo &t) { Pos p; p.ppq = t.ppqPos; p.loop = (t.flags & kVstTransportCycleActive) && t.cycleEndPos > t.cycleStartPos && usable(t.cycleStartPos) && usable(t.cycleEndPos); if (p.loop) { p.cs = t.cycleStartPos; p.ce = t.cycleEndPos; } if ((t.flags & kVstBarsValid) && (t.flags & kVstTimeSigValid) && t.timeSigNumerator > 0 && t.timeSigDenominator > 0) { p.bar = t.barStartPos; p.len = 4.0 * t.timeSigNumerator / t.timeSigDenominator; } return p; }
/* Is this first position a count-in, wrapped into the loop? The bars it lasts (1..4), 0 = no. blk: beats per block. most: beats until it is over
 * for certain (a loop shorter than four bars cannot tell 1 bar from 1 + the loop; there the jump ends it) */
inline int bars(const VstTimeInfo &t, double blk, double tempo, double sr, double &most)
{
    const Pos p = pos(t); if (!p.loop || !usable(p.ppq)) return 0;
    const double per = t.samplePos >= 1 && t.samplePos < 1e12 ? p.ppq / t.samplePos : tempo / 60.0 / sr; if (!(per > 1e-9 && per < 1e-2)) return 0;   // beats per sample, as the MPC worked it out
    const double bar = t.timeSigNumerator > 0 && t.timeSigDenominator > 0 ? 4.0 * t.timeSigNumerator / t.timeSigDenominator : 4.0, tol = 3.0 * blk + 0.01;
    const int64_t L = std::llround((p.ce - p.cs) / per); if (L < 1000) return 0; const uint64_t R = (~(uint64_t)0 % (uint64_t)L + 1) % (uint64_t)L;
    const double len = (double)L * per; if (p.ppq < p.cs - 0.01 || p.ppq > p.ce + 0.01) return 0;
    if (p.ppq < p.cs + tol) return 0;   // at the top: a plain start
    auto off = [&](double x) { x = std::fmod(x, len); if (x < 0) x += len; return x > len / 2 ? x - len : x; };   // distance round the loop
    const double left = p.ppq - (double)R * per;   // = -(what is left of the count-in), but for whole loops
    for (int k = 1; k <= 4; ++k) if (std::fabs(off(left + k * bar)) <= tol) { const bool plain = std::fabs(off((double)R * per)) <= tol; most = (plain || len >= 4 * bar - tol ? k : 4) * bar; return k; }
    return 0;
}
enum { On = 0, Loop, Moved };   // from one block to the next: moved on, went round the loop, went somewhere else
inline int step(const Pos &a, double blk, const Pos &b)
{
    const double e = a.ppq + blk, tol = 3.0 * blk + 0.01; if (std::fabs(b.ppq - e) <= tol) return On;
    for (const Pos *p : {&a, &b}) if (p->loop && e >= p->ce - tol && std::fabs(b.ppq - (e - (p->ce - p->cs))) <= tol) return Loop;
    return Moved;
}
inline bool onBeat(double x, double blk) { return std::fabs(x - std::floor(x + 0.5)) <= 3.0 * blk + 0.01; }
/* a jump from the end of a bar (where a sequence ends) to a beat: the next sequence */
inline bool nextSequence(const Pos &a, double blk, const Pos &b)
{
    const double e = a.ppq + blk, tol = 3.0 * blk + 0.01; if (!onBeat(b.ppq, blk)) return false; if (a.len <= 0) return onBeat(e, blk);
    return std::fabs(e - (a.bar + a.len)) <= tol || std::fabs(e - a.bar) <= tol;
}
/* v2.10.3. For about 1 in 100 pairs of tempo and loop length the false position reaches the loop's end just when the count-in is over, and then nothing
 * jumps: true for such a pair. The end of the loop is the real start there. */
inline bool seam(const VstTimeInfo &t, double blk, double tempo, double sr)
{
    const Pos p = pos(t); const double per = t.samplePos >= 1 && t.samplePos < 1e12 ? p.ppq / t.samplePos : tempo / 60.0 / sr; if (!p.loop || !(per > 1e-9 && per < 1e-2)) return false;
    const int64_t L = std::llround((p.ce - p.cs) / per); if (L < 1000) return false; const uint64_t R = (~(uint64_t)0 % (uint64_t)L + 1) % (uint64_t)L; return (double)std::min(R, (uint64_t)L - R) * per <= 6.0 * blk + 0.02;
}
/* v2.10.2. The bar comes from another counter (0x2032b68), which stands still at the place playing will start from until the count-in is over. So a
 * position outside that bar is a count-in. Inside it nothing is certain only while that bar is the first one and a loop is on: */
inline bool inBar(const Pos &p, double blk) { const double tol = 3.0 * blk + 0.01; return p.len <= 0 || (p.ppq >= p.bar - tol && p.ppq <= p.bar + p.len + tol); }
enum What { Real = 0, Count, Maybe };
/* played: beats since the MPC said it plays (-1: it came to the top by going round the loop, that is no start). most: beats after which it cannot be a count-in any more */
inline What look(const VstTimeInfo &t, double blk, double tempo, double sr, bool rec, bool useBar, double played, double &most)
{
    const Pos p = pos(t); const bool b = useBar && p.len > 0; if (b) { if (!inBar(p, blk)) { most = 4 * p.len; return Count; } if (p.bar > 0.05) return Real; }
    if (played >= 0 && p.loop && p.ppq >= p.cs - 0.01 && p.ppq <= p.cs + played + 3.0 * blk + 0.01) return Real;   // from the top
    if (bars(t, blk, tempo, sr, most)) return Count;
    if (b && rec && p.loop) { most = 2 * p.len; return Maybe; }   // recording, somewhere in the first bar: wait. The next bar number, or the jump, tells
    return Real;
}
}
