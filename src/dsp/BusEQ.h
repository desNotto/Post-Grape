// Post-Grape — Module 1: Bus EQ.
// Four bands per target, then shared cuts and trim.
#pragma once
#include "Halfband.h"
#include <complex>

#include "Svf.h"

namespace pg
{
enum class EqBandType { Bell = 0, Notch, LowShelf, HighShelf };
enum class EqTarget { Stereo = 0, Mid, Side };

struct EqBandSettings
{
    double freq = 1000.0, gainDb = 0.0, q = 1.0;
    EqBandType type = EqBandType::Bell;
    EqTarget target = EqTarget::Stereo;
    bool operator== (const EqBandSettings&) const = default;
};

struct EqSettings
{
    int stages = 1;
    bool linear = false;
    double hpFreq = 25.0;
    bool hpSteep = false; // false = 12 dB/oct, true = 18 dB/oct
    double lpFreq = 16000.0;
    double outDb = 0.0;
    std::array<EqBandSettings, 4> bands;
    std::array<EqBandSettings, 8> extra {};
    bool operator== (const EqSettings&) const = default;
};

inline SvfType toSvfType (EqBandType t) noexcept
{
    switch (t)
    {
        case EqBandType::Notch: return SvfType::Notch;
        case EqBandType::LowShelf: return SvfType::LowShelf;
        case EqBandType::HighShelf: return SvfType::HighShelf;
        default: return SvfType::Bell;
    }
}

// Shelf filters with high Q make big bumps. Limit the shelf Q.
inline double bandQ (const EqBandSettings& b) noexcept
{
    if (b.type == EqBandType::LowShelf || b.type == EqBandType::HighShelf)
        return clampv (b.q, 0.3, 2.0);
    return b.q;
}

constexpr double kQ12 = 0.70710678118654752;

// Magnitude on the oversampled frequency grid. The third-order Butterworth
// uses a Q=1 biquad and a single real pole.
struct EqResponse
{
    SvfCoefs hp, lp;
    std::array<SvfCoefs, 12> filters;
    EqSettings cfg;
    double rate {};

    void design (const EqSettings& settings, double sampleRate)
    {
        cfg = settings;
        rate = sampleRate * (1 << cfg.stages);
        hp.design (SvfType::HighPass, rate, cfg.hpFreq, cfg.hpSteep ? 1 : kQ12);
        lp.design (SvfType::LowPass, rate, cfg.lpFreq, cfg.hpSteep ? 1 : kQ12);
        for (size_t i = 0; i < filters.size(); ++i)
        {
            const auto& b = i < 4 ? cfg.bands[i] : cfg.extra[i-4];
            filters[i].design (toSvfType (b.type), rate, b.freq, bandQ (b), b.gainDb);
        }
    }

    double magnitude (double f, int target, bool combine) const
    {
        if (f <= 0) return 0;
        double v = std::abs (hp.response (f, rate) * lp.response (f, rate));
        if (cfg.hpSteep)
        {
            const double w = std::tan (kPi*f/rate);
            const double a = std::tan (kPi*cfg.hpFreq/rate), b = std::tan (kPi*cfg.lpFreq/rate);
            v *= w*b / std::sqrt ((w*w+a*a)*(w*w+b*b));
        }
        for (size_t i = 0; i < filters.size(); ++i)
        {
            const auto& band = i < 4 ? cfg.bands[i] : cfg.extra[i-4];
            if ((int) band.target == target || (combine && band.target == EqTarget::Stereo))
                v *= std::abs (filters[i].response (f, rate));
        }
        return v;
    }
};

#include "LinearEq.inc"

class BusEQ : public Module
{
public:
    void setSettings (const EqSettings& s) noexcept { pending = s; }
    int latency() const { return pending.linear ? LinearEq::delay : 0; }

    void prepare (double sampleRate, int) override
    {
        baseRate = sampleRate;
        linear.prepare (sampleRate);
        for (auto& o : os) o.prepare (1, 8);
        configure();
    }

    void configure()
    {
        fs = baseRate * (1 << pending.stages);
        for (auto* sm : { &hpF, &lpF, &outGain })
            sm->prepare (fs, 30.0);
        for (size_t i = 0; i < 12; ++i)
            for (auto* sm : { &bf[i], &bg[i], &bq[i] }) sm->prepare (fs, 30.0);
        current = pending;
        snapSmoothers();
        updateAll();
        reset();
    }

    void reset() override
    {
        linear.reset();
        for (auto& o : os) o.reset();
        post = {};
        for (auto& s : hpA) s.reset();
        for (auto& s : lp) s.reset();
        for (auto& b : bandState)
            for (auto& s : b) s.reset();
    }

    void process (double* L, double* R, int n) noexcept override
    {
        if (pending.stages != current.stages || pending.linear != current.linear)
            configure();
        if (pending.linear)
        {
            current = pending;
            linear.process (L, R, n, current);
            return;
        }
        double a[8], b[8];
        for (int j = 0; j < n; ++j)
        {
            os[0].upsample (L[j], a, pending.stages);
            os[1].upsample (R[j], b, pending.stages);
            run (a, b, 1 << pending.stages, j == 0);
            L[j] = os[0].downsample (a, pending.stages);
            R[j] = os[1].downsample (b, pending.stages);
        }
    }

    void run (double* L, double* R, int n, bool first) noexcept
    {
        if (first)
        {
            // Discrete changes: reset the states that change topology.
            if (pending.hpSteep != current.hpSteep)
            {
                for (auto& s : hpA) s.reset();
                for (auto& s : lp) s.reset();
                post = {};
            }
            for (size_t b = 0; b < 12; ++b)
                if (band (pending, b).target != band (current, b).target)
                    for (auto& s : bandState[b]) s.reset();

            current = pending;
            setTargets();
        }

        for (int i = 0; i < n; ++i)
        {
            if (anySmoothing())
                updateAll();
            else if (needUpdate)
            {
                updateAll();
                needUpdate = false;
            }

            double l = L[i], r = R[i];

            // Parametric bands
            for (size_t b = 0; b < 12; ++b)
            {
                const auto& c = cBand[b];
                switch (band (current, b).target)
                {
                    case EqTarget::Stereo:
                        l = bandState[b][0].process (c, l);
                        r = bandState[b][1].process (c, r);
                        break;
                    case EqTarget::Mid:
                    {
                        double m = 0.5 * (l + r), s = 0.5 * (l - r);
                        m = bandState[b][0].process (c, m);
                        l = m + s; r = m - s;
                        break;
                    }
                    case EqTarget::Side:
                    {
                        double m = 0.5 * (l + r), s = 0.5 * (l - r);
                        s = bandState[b][0].process (c, s);
                        l = m + s; r = m - s;
                        break;
                    }
                }
            }

            l = hpA[0].process (cHpA, l);
            r = hpA[1].process (cHpA, r);
            if (current.hpSteep)
            {
                auto pole = [] (double x, double& state, double coeff) {
                    const double v = (x-state)*coeff;
                    state += 2*v;
                    return state-v;
                };
                l -= pole (l, post[0], highPole);
                r -= pole (r, post[1], highPole);
                l = pole (l, post[2], lowPole);
                r = pole (r, post[3], lowPole);
            }
            // Low-pass
            l = lp[0].process (cLp, l);
            r = lp[1].process (cLp, r);

            const double og = outGain.next();
            L[i] = l * og;
            R[i] = r * og;
        }
    }

    // Coefficients for the display (uses the current target values).
    static void designBand (const EqBandSettings& b, double fs, SvfCoefs& c) noexcept
    {
        c.design (toSvfType (b.type), fs, b.freq, bandQ (b), b.gainDb);
    }

private:
    static const EqBandSettings& band (const EqSettings& s, size_t i)
    {
        return i < 4 ? s.bands[i] : s.extra[i-4];
    }
    void setTargets() noexcept
    {
        hpF.set (std::log (current.hpFreq));
        lpF.set (std::log (current.lpFreq));
        outGain.set (dbToGain (current.outDb));
        for (size_t b = 0; b < 12; ++b)
        {
            bf[b].set (std::log (band (current, b).freq));
            bg[b].set (band (current, b).gainDb);
            bq[b].set (std::log (bandQ (band (current, b))));
            if (band (current, b).type != lastType[b])
            {
                lastType[b] = band (current, b).type;
                needUpdate = true;
            }
        }
        if (current.hpSteep != lastSteep)
        {
            lastSteep = current.hpSteep;
            needUpdate = true;
        }
    }

    void snapSmoothers() noexcept
    {
        hpF.reset (std::log (current.hpFreq));
        lpF.reset (std::log (current.lpFreq));
        outGain.reset (dbToGain (current.outDb));
        for (size_t b = 0; b < 12; ++b)
        {
            bf[b].reset (std::log (band (current, b).freq));
            bg[b].reset (band (current, b).gainDb);
            bq[b].reset (std::log (bandQ (band (current, b))));
            lastType[b] = band (current, b).type;
        }
        lastSteep = current.hpSteep;
    }

    bool anySmoothing() const noexcept
    {
        if (hpF.isActive() || lpF.isActive())
            return true;
        for (size_t b = 0; b < 12; ++b)
            if (bf[b].isActive() || bg[b].isActive() || bq[b].isActive())
                return true;
        return false;
    }

    void updateAll() noexcept
    {
        const double hp = std::exp (hpF.next());
        const double lpHz = std::exp (lpF.next());
        const double q = current.hpSteep ? 1.0 : kQ12;
        cHpA.design (SvfType::HighPass, fs, hp, q);
        cLp.design (SvfType::LowPass, fs, lpHz, q);
        highPole = 1 / (1 + 1/std::tan (kPi*hp/fs));
        lowPole = 1 / (1 + 1/std::tan (kPi*lpHz/fs));

        for (size_t b = 0; b < 12; ++b)
            cBand[b].design (toSvfType (band (current, b).type), fs,
                             std::exp (bf[b].next()), std::exp (bq[b].next()), bg[b].next());
    }

    LinearEq linear;
    Oversampler os[2];
    double baseRate = 48000, highPole {}, lowPole {};
    std::array<double, 4> post {};
    double fs = 48000.0;
    EqSettings pending, current;
    Smoother hpF, lpF, outGain;
    std::array<Smoother, 12> bf, bg, bq;
    std::array<EqBandType, 12> lastType {};
    bool lastSteep = false, needUpdate = true;

    SvfCoefs cHpA, cLp;
    std::array<SvfCoefs, 12> cBand;
    std::array<SvfState, 2> hpA, lp;
    std::array<std::array<SvfState, 2>, 12> bandState;
};
} // namespace pg
