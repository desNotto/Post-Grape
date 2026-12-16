// Post-Grape — Module 2: Bus Compressor (low band only).
// LR4 crossover at 80-350 Hz. The compressor operates on the low band.
// The high band passes without change. Sidechain HPF, stereo link. Zero latency.
#pragma once

#include "Svf.h"
#include <atomic>

namespace pg
{
struct CompSettings
{
    double splitHz = 160.0;
    double thresholdDb = -12.0;
    double ratio = 3.0;
    double attackMs = 10.0;
    double releaseMs = 120.0;
    double scHpfHz = 20.0;
    double link = 1.0;      // 0..1
    double makeupDb = 0.0;
};

class BusComp : public Module
{
public:
    void setSettings (const CompSettings& s) noexcept { st = s; }

    // Gain reduction in dB (positive value). For the meter.
    std::atomic<float> grDb { 0.0f };

    // Three seconds of peak pairs, each point covers 10 ms.
    static constexpr unsigned size = 300;
    std::array<std::atomic<unsigned>, size> history {};
    std::atomic<unsigned> cursor { 0 };

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        interval = std::max (1, (int) std::round (fs / 100));
        split.prepare (fs, 30.0);
        sc.prepare (fs, 30.0);
        makeup.prepare (fs, 30.0);
        split.reset (std::log (st.splitHz));
        sc.reset (std::log (st.scHpfHz));
        makeup.reset (dbToGain (st.makeupDb));
        updateFilters();
        reset();
    }

    void reset() override
    {
        for (auto& x : xo) x.reset();
        for (auto& s : scState) s.reset();
        env[0] = env[1] = 0.0;
        grDb.store (0.0f);
        for (auto& point : history) point.store (0, std::memory_order_relaxed);
        cursor.store (0);
        count = 0;
        before = after = reduction = 0;
    }

    void process (double* L, double* R, int n) noexcept override
    {
        split.set (std::log (st.splitHz));
        sc.set (std::log (st.scHpfHz));
        makeup.set (dbToGain (st.makeupDb));

        const double aAtt = std::exp (-1.0 / (std::max (0.05, st.attackMs) * 0.001 * fs));
        const double aRel = std::exp (-1.0 / (std::max (1.0, st.releaseMs) * 0.001 * fs));
        const double T = st.thresholdDb, ratio = std::max (1.0, st.ratio);
        const double knee = 6.0, link = clampv (st.link, 0.0, 1.0);
        double maxGr = 0.0;

        for (int i = 0; i < n; ++i)
        {
            if (split.isActive() || sc.isActive())
            {
                split.next();
                sc.next();
                updateFilters();
            }
            const double mk = makeup.next();

            double low[2], high[2], lvl[2];
            double in[2] = { L[i], R[i] };
            for (int c = 0; c < 2; ++c)
            {
                xo[c].split (in[c], low[c], high[c]);
                const double s = scState[c].process (cSc, low[c]);
                lvl[c] = gainToDb (std::abs (s));
            }

            const double lmax = std::max (lvl[0], lvl[1]);
            double g[2];
            for (int c = 0; c < 2; ++c)
            {
                const double x = (1.0 - link) * lvl[c] + link * lmax;
                const double y = staticCurve (x, T, ratio, knee);
                const double target = y - x; // <= 0
                const double a = target < env[c] ? aAtt : aRel;
                env[c] = a * env[c] + (1.0 - a) * target;
                const double gain = dbToGain (env[c]);
                g[c] = gain * mk;
                before = std::max (before, std::abs (low[c]));
                after = std::max (after, std::abs (low[c]) * gain);
                reduction = std::max (reduction, -env[c]);
                maxGr = std::max (maxGr, -env[c]);
            }

            if (++count == interval)
            {
                // Three 10-bit fields in tenths of a dB. Level zero denotes -60 dBFS.
                const auto level = [] (double peak) {
                    return (unsigned) std::round (clampv (gainToDb (peak) + 60.0, 0.0, 72.0) * 10);
                };
                const unsigned pos = cursor.load (std::memory_order_relaxed);
                const auto gr = (unsigned) std::round (std::min (reduction, 60.0) * 10);
                history[pos].store (level (before) | (level (after) << 10) | (gr << 20), std::memory_order_relaxed);
                cursor.store ((pos + 1) % size, std::memory_order_release);
                count = 0;
                before = after = reduction = 0;
            }
            L[i] = high[0] + low[0] * g[0];
            R[i] = high[1] + low[1] * g[1];
        }

        grDb.store ((float) maxGr);
    }

    static double staticCurve (double x, double T, double ratio, double knee) noexcept
    {
        const double d = x - T;
        if (2.0 * d < -knee)
            return x;
        if (2.0 * d > knee)
            return T + d / ratio;
        const double t = d + knee * 0.5;
        return x + (1.0 / ratio - 1.0) * t * t / (2.0 * knee);
    }

private:
    void updateFilters() noexcept
    {
        const double f = std::exp (split.value());
        for (auto& x : xo) x.design (fs, f);
        cSc.design (SvfType::HighPass, fs, std::exp (sc.value()), 0.70710678118654752);
    }

    int interval = 480, count = 0;
    double before = 0, after = 0, reduction = 0;
    double fs = 48000.0;
    CompSettings st;
    Smoother split, sc, makeup;
    std::array<LR4Crossover, 2> xo;
    std::array<SvfState, 2> scState;
    SvfCoefs cSc;
    double env[2] = { 0.0, 0.0 };
};
} // namespace pg
