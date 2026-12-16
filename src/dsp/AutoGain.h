// Post-Grape — Module 8: Auto-Gain (the last module of the chain).
// Measures the loudness at the plugin input and at the plugin output.
// Sets the output loudness equal to the input loudness. Zero latency.
//
// Detection: LUFS (K-weighting, ITU-R BS.1770) or RMS (no weighting).
// AUTO measures SPEED seconds of active audio, then keeps a fixed correction.
// A positive gain never pushes the peaks above the ceiling.
#pragma once

#include "Svf.h"
#include <atomic>

namespace pg
{
struct AutoGainSettings
{
    double speedSec = 3.0;  // 1..10
    double rangeDb = 12.0;  // 0..24
    double trimDb = 0.0;    // -12..+12
    bool lufs = true;       // true = LUFS (K-weighting), false = RMS
    double ceilingDb = 0.0; // peak limit for positive gain (limiter ceiling)
};

// Loudness detector for one stereo signal.
class LoudnessDetector
{
public:
    void prepare (double fs)
    {
        // K-weighting: high shelf +4 dB at 1682 Hz, then high-pass at 38 Hz.
        shelf.design (SvfType::HighShelf, fs, 1681.97, 0.7071, 3.99984);
        hp.design (SvfType::HighPass, fs, 38.135, 0.5003);
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : sShelf) s.reset();
        for (auto& s : sHp) s.reset();
        energy = 0.0;
    }
    // Returns the instantaneous power of one sample pair.
    inline double power (double l, double r, bool lufs) noexcept
    {
        if (lufs)
        {
            l = sHp[0].process (hp, sShelf[0].process (shelf, l));
            r = sHp[1].process (hp, sShelf[1].process (shelf, r));
            return l * l + r * r; // BS.1770: sum of the channel powers
        }
        return 0.5 * (l * l + r * r); // RMS: mean of the channels
    }
    inline void integrate (double p, double a) noexcept { energy = a * energy + (1.0 - a) * p; }
    double energy = 0.0;

    // Level in LUFS or dBFS (RMS).
    static double levelDb (double e, bool lufs) noexcept
    {
        return (lufs ? -0.691 : 0.0) + 10.0 * std::log10 (std::max (e, 1.0e-12));
    }

private:
    SvfCoefs shelf, hp;
    std::array<SvfState, 2> sShelf, sHp;
};

class AutoGain : public Module
{
public:
    void setSettings (const AutoGainSettings& s) noexcept { st = s; }
    // The unprocessed plugin input of the current block (n samples).
    void setInput (const double* l, const double* r) noexcept { inL = l; inR = r; }

    void requestMatch() noexcept { command.store (1); }
    bool measuring() const noexcept { return command.load() == 1 || busy.load(); }
    float correction() const noexcept { return saved.load(); }
    void restore (float db) noexcept
    {
        saved.store (clampv (db, -24.0f, 24.0f));
        command.store (2);
    }

    // Meter values.
    std::atomic<float> gainDb { 0.0f }, inLevel { -100.0f }, outLevel { -100.0f };

    static constexpr double kGateDb = -60.0;

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        detIn.prepare (fs);
        detOut.prepare (fs);
        ramp.prepare (fs, 50.0);
        trim.prepare (fs, 50.0);
        trim.reset (st.trimDb);
        peakRel = std::exp (-1.0 / (0.5 * fs));
        reset();
    }

    void reset() override
    {
        detIn.reset();
        detOut.reset();
        match = saved.load();
        ramp.reset (match);
        if (busy.load()) startWindow();
        peakEnv = 0.0;

        gainDb.store (0.0f);
    }

    void process (double* L, double* R, int n) noexcept override
    {
        trim.set (st.trimDb);
        const int request = command.exchange (0);
        if (request == 2)
        {
            busy.store (false);
            remaining = 0;
            match = saved.load();
            ramp.set (match);
        }
        if (request == 1 || (busy.load() && mode != st.lufs))
        {
            startWindow();
            busy.store (true);
        }
        const double aDet = std::exp (-1.0 / (0.3 * fs));
        const double range = clampv (st.rangeDb, 0.0, 48.0);
        const double ceil = dbToGain (std::min (0.0, st.ceilingDb));
        const double gateE = std::pow (10.0, (kGateDb + (st.lufs ? 0.691 : 0.0)) / 10.0);
        double last = 0.0;

        for (int i = 0; i < n; ++i)
        {
            const double xl = inL != nullptr ? inL[i] : L[i];
            const double xr = inR != nullptr ? inR[i] : R[i];
            const double pi = detIn.power (xl, xr, st.lufs);
            const double po = detOut.power (L[i], R[i], st.lufs);
            detIn.integrate (pi, aDet);
            if (remaining > 0)
            {
                frameIn += pi;
                frameOut += po;
                if (++count >= frameSize)
                {
                    if (frameIn > gateE * count && frameOut > gateE * count * 0.001)
                    {
                        sumIn += frameIn;
                        sumOut += frameOut;
                        if (--remaining == 0)
                        {
                            match = clampv (10.0 * std::log10 (sumIn / sumOut), -range, range);
                            saved.store ((float) match);
                            ramp.set (match);
                            busy.store (false);
                        }
                    }
                    frameIn = frameOut = 0.0;
                    count = 0;
                }
            }
            double g = clampv (ramp.next(), -range, range) + trim.next();

            // Peak safety for positive gain.
            const double pk = std::max (std::abs (L[i]), std::abs (R[i]));
            peakEnv = pk > peakEnv ? pk : peakEnv * peakRel;
            if (g > 0.0 && peakEnv > 1.0e-9)
                g = std::min (g, gainToDb (ceil / peakEnv));

            const double lin = dbToGain (g);
            L[i] *= lin;
            R[i] *= lin;
            if (g > 0.0) // a boost must not make new overs
            {
                L[i] = clampv (L[i], -ceil, ceil);
                R[i] = clampv (R[i], -ceil, ceil);
            }
            detOut.integrate (po * lin * lin, aDet);
            last = g;
        }

        gainDb.store ((float) last);
        inLevel.store ((float) LoudnessDetector::levelDb (detIn.energy, st.lufs));
        outLevel.store ((float) LoudnessDetector::levelDb (detOut.energy, st.lufs));
        inL = inR = nullptr;
    }

    double matchedGainDb() const noexcept { return match; }

private:
    double fs = 48000.0;
    AutoGainSettings st;
    LoudnessDetector detIn, detOut;
    Smoother trim;
    double match = 0.0, peakEnv = 0.0, peakRel = 0.9999;
    void startWindow() noexcept
    {
        mode = st.lufs;
        count = 0;
        frameIn = frameOut = sumIn = sumOut = 0.0;
        frameSize = (int) std::lround (fs * 0.01);
        remaining = (int) std::lround (clampv (st.speedSec, 1.0, 10.0) * 100);
    }
    Smoother ramp;
    std::atomic<int> command { 0 };
    std::atomic<bool> busy { false };
    std::atomic<float> saved { 0 };
    int remaining = 0, count = 0, frameSize = 480;
    double frameIn = 0, frameOut = 0, sumIn = 0, sumOut = 0;
    bool mode = true;
    const double* inL = nullptr;
    const double* inR = nullptr;
};
} // namespace pg
