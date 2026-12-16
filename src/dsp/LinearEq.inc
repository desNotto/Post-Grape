// Overlap-save with a symmetric windowed FIR. Keep only the baseband
// bins of the oversampled response (ideal interpolation and decimation).
class LinearEq
{
    using C = std::complex<double>;
    using Buffer = std::vector<C>;
    static constexpr int N = 8192, hop = 2048, radius = (N-hop)/2;
    Buffer roots, work, kernel[2];
    std::vector<double> input[2], output[2];
    double fs {};
    int pos {};
    bool valid {};
    EqSettings last;

    void fft (Buffer& x, bool inverse)
    {
        for (int i = 1, j = 0; i < N; ++i)
        {
            int bit = N/2;
            while (j & bit) { j ^= bit; bit >>= 1; }
            j ^= bit;
            if (i < j) std::swap (x[i], x[j]);
        }
        for (int step = 1; step < N; step *= 2)
            for (int i = 0; i < N; i += step*2)
                for (int j = 0; j < step; ++j)
                {
                    const C w = roots[j*(N/2/step)];
                    const C a = x[i+j], b = x[i+j+step] * (inverse ? std::conj (w) : w);
                    x[i+j] = a+b;
                    x[i+j+step] = a-b;
                }
        if (inverse) for (auto& v : x) v /= N;
    }

    void render (const EqSettings& s)
    {
        EqResponse response;
        const bool changed = !valid || s != last;
        if (changed) response.design (s, fs);
        for (int c = 0; c < 2; ++c)
        {
            auto& h = kernel[c];
            if (changed)
            {
                for (int k = 0; k <= N/2; ++k)
                    h[k] = h[(N-k)%N] = response.magnitude (fs*k/N, c+1, true) * dbToGain (s.outDb);
                fft (h, true);
                std::rotate (h.begin(), h.end()-radius, h.end());
                for (int k = 0; k < N; ++k)
                {
                    const double a = std::abs (k-radius) / (double) radius;
                    const double w = a <= 0.75 ? 1 : a >= 1 ? 0 : 0.5+0.5*std::cos (kPi*(a-0.75)*4);
                    h[k] = h[k].real()*w;
                }
                fft (h, false);
            }
            auto& x = input[c];
            for (int k = 0; k < N; ++k) work[k] = x[k];
            fft (work, false);
            for (int k = 0; k < N; ++k) work[k] *= h[k];
            fft (work, true);
            for (int k = 0; k < hop; ++k) output[c][k] = work[N-hop+k].real();
            std::move (x.begin()+hop, x.end(), x.begin());
        }
        last = s;
        valid = true;
    }
public:
    static constexpr int delay = hop + radius;
    void prepare (double rate)
    {
        fs = rate;
        roots.resize (N/2);
        for (int i = 0; i < N/2; ++i) roots[i] = std::polar (1.0, -2*kPi*i/N);
        work.resize (N);
        for (int c = 0; c < 2; ++c)
        {
            kernel[c].resize (N);
            input[c].resize (N);
            output[c].resize (hop);
        }
        reset();
    }
    void reset()
    {
        pos = 0;
        valid = false;
        for (auto& x : input) std::fill (x.begin(), x.end(), 0);
        for (auto& x : output) std::fill (x.begin(), x.end(), 0);
    }
    void process (double* l, double* r, int n, const EqSettings& s)
    {
        for (int i = 0; i < n; ++i)
        {
            input[0][N-hop+pos] = (l[i]+r[i])*0.5;
            input[1][N-hop+pos] = (l[i]-r[i])*0.5;
            l[i] = output[0][pos]+output[1][pos];
            r[i] = output[0][pos]-output[1][pos];
            if (++pos == hop) { render (s); pos = 0; }
        }
    }
};
