#pragma once
// Autotune Live – Echtzeit-Engine: YIN-Pitch-Tracking + TD-PSOLA (formanterhaltend).
// Keine Speicherallokation im Audio-Thread (alles in prepare()).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

struct PitchFrame { float m = 0, c = 0, tn = 0, inPk = 0, outPk = 0; };

struct TunerParams
{
    std::array<int, 12> cls {};   // erlaubte Tonklassen (0..11)
    int nCls = 0;
    float rt = 0.f;               // Retune-Zeit in Sekunden
    float flex = 0.f;             // Toleranz in Halbtönen
    float vib = 1.f;              // Vibrato-Erhalt 0..1
    float str = 1.f;              // Stärke 0..1
    float mix = 1.f;              // Dry/Wet 0..1
    float ref = 440.f;            // Kammerton
};

class Tuner
{
public:
    void prepare (double sampleRate, float fmin)
    {
        sr = sampleRate;
        tmin = (int) std::floor (sr / 1000.0);
        tmax = (int) std::ceil (sr / fmin);
        hop = std::max (128, (int) std::lround (sr / 187.5));
        W = std::max (768, (int) (1.3 * tmax));
        DL = (int) std::ceil (2.5 * tmax) + 16;
        ib.assign (kSize, 0.f); ob.assign (kSize, 0.f); wb.assign (kSize, 0.f);
        cm.assign ((size_t) tmax + 3, 0.f);
        reset();
    }

    void reset()
    {
        std::fill (ib.begin(), ib.end(), 0.f); std::fill (ob.begin(), ob.end(), 0.f); std::fill (wb.begin(), wb.end(), 0.f);
        n = 0; last = 0; ts = 0; f = 0; r = 1; st = 0; nh = 0; un = 0;
        hasTn = hasSlow = hasPm = false; pol = 1; ip = op = 0;
    }

    int latency() const { return DL; }
    void setParams (const TunerParams& np) { p = np; }

    // inp/out: Mono-Block (Länge L <= kSize/4). post: Callable(PitchFrame) einmal pro Analyse-Schritt.
    template <class Post>
    void process (const float* inp, float* out, int L, Post&& post)
    {
        const int64_t n0 = n;
        for (int i = 0; i < L; ++i)
        {
            const float v = inp[i];
            ib[idx (n0 + i)] = v;
            const float a = std::abs (v);
            if (a > ip) ip = a;
        }
        n += L;

        while (n - last >= hop)
        {
            last += hop;
            PitchFrame fr = step();
            fr.inPk = ip; fr.outPk = op; ip = op = 0;
            post (fr);
        }

        for (;;)
        {
            const double P = f > 0 ? sr / f : sr / 150.0;
            if (ts + 1.45 * P + 2 > (double) n) break;

            const int64_t tsi = (int64_t) std::floor (ts);
            const int Pm = std::max (2, (int) std::lround (P));
            int64_t m = tsi;

            if (f > 0)
            {
                int64_t c = tsi;
                if (hasPm)
                {
                    const auto k = (int64_t) std::floor (((double) tsi - (double) pm) / P + .25);
                    c = k <= 0 ? pm : pm + (int64_t) std::llround ((double) k * P);
                }
                if (hasPm && c == pm)
                    m = c;
                else
                {
                    float bp = -1e9f, bn = -1e9f;
                    int64_t mp = c, mn = c;
                    const int hh = std::max (2, (int) std::floor (P / (hasPm ? 6 : 4)));
                    for (int64_t i = c - hh; i <= c + hh; ++i)
                    {
                        const float v = ib[idx (i)];
                        if (v > bp)  { bp = v;  mp = i; }
                        if (-v > bn) { bn = -v; mn = i; }
                    }
                    if (pol > 0 && bn > 1.4f * bp) pol = -1; else if (pol < 0 && bp > 1.4f * bn) pol = 1;
                    m = pol > 0 ? mp : mn;
                }
                pm = m; hasPm = true;
            }
            else hasPm = false;

            const int Lw = 2 * Pm + 1;
            for (int j = 0; j < Lw; ++j)
            {
                const float w = .5f - .5f * std::cos (6.2831853f * (float) j / (float) (Lw - 1));
                const size_t o = idx (tsi - Pm + j);
                ob[o] += ib[idx (m - Pm + j)] * w;
                wb[o] += w;
            }
            ts += f > 0 ? P / r : P;
        }

        const float mx = p.mix;
        for (int i = 0; i < L; ++i)
        {
            const int64_t k = n0 + i - DL;
            float y = 0.f;
            if (k >= 0)
            {
                const size_t x = idx (k);
                const float w = wb[x];
                y = mx * (w > 1e-3f ? ob[x] / w : 0.f) + (1.f - mx) * ib[x];
                ob[x] = 0.f; wb[x] = 0.f;
            }
            out[i] = y;
            const float a = std::abs (y);
            if (a > op) op = a;
        }
    }

private:
    static constexpr int kSize = 32768;
    static constexpr int64_t kMask = kSize - 1;
    static size_t idx (int64_t x) { return (size_t) (x & kMask); }

    double snapNote (double m) const
    {
        if (p.nCls == 0) return m;
        const double b = std::floor (m / 12.0) * 12.0;
        double best = m, bd = 1e9;
        for (int o = -12; o <= 12; o += 12)
            for (int i = 0; i < p.nCls; ++i)
            {
                const double v = b + o + p.cls[(size_t) i], d = std::abs (v - m);
                if (d < bd) { bd = d; best = v; }
            }
        return best;
    }

    float detect()
    {
        const int64_t s = n - W - tmax;
        if (s < 0) return 0.f;
        double e = 0;
        for (int j = 0; j < W; ++j) { const float v = ib[idx (s + tmax + j)]; e += (double) v * v; }
        if (std::sqrt (e / W) < .008) return 0.f;

        double sum = 0; int best = -1;
        for (int t = 1; t <= tmax; ++t)
        {
            double d = 0;
            for (int j = 0; j < W; j += 2) { const float q = ib[idx (s + j)] - ib[idx (s + j + t)]; d += (double) q * q; }
            sum += d;
            cm[(size_t) t] = sum > 0 ? (float) (d * t / sum) : 1.f;
            if (best < 0) { if (t >= tmin && cm[(size_t) t] < .18f) best = t; }
            else if (cm[(size_t) t] < cm[(size_t) best]) best = t;
            else break;
        }
        if (best < 0) return 0.f;
        double tr = best;
        if (best > 1 && best < tmax)
        {
            const double a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1], dn = a - 2 * b + c;
            if (dn != 0) tr = best + (a - c) / (2 * dn);
        }
        return (float) (sr / tr);
    }

    PitchFrame step()
    {
        PitchFrame out;
        const double hopT = hop / sr;
        const float fd = detect();
        if (fd > 0)
        {
            const double raw = 69 + 12 * std::log2 ((double) fd / p.ref);
            if (nh < 3) h[(size_t) nh++] = raw; else { h[0] = h[1]; h[1] = h[2]; h[2] = raw; }
            double md = raw;
            if (nh == 3) md = std::max (std::min (h[0], h[1]), std::min (std::max (h[0], h[1]), h[2]));

            const double cand = snapNote (md);
            if (! hasTn) { tn = cand; hasTn = true; }
            else if (cand != tn && std::abs (md - cand) < std::abs (md - tn) - .15) { tn = cand; slow = md; hasSlow = true; }
            if (! hasSlow) { slow = md; hasSlow = true; }
            slow += (md - slow) * (1 - std::exp (-hopT / .12));

            const double ad = std::abs (md - tn), full = tn + p.vib * (md - slow);
            const double k = p.flex <= 0 ? 1.0 : std::min (1.0, std::max (0.0, (ad - p.flex) / std::max (.15, (double) p.flex)));
            const double want = k * (full - md);
            const double a = p.rt <= 0 ? 1.0 : 1 - std::exp (-hopT / p.rt);
            st += a * (want - st);
            const double sh = st * p.str;

            f = p.ref * std::pow (2.0, (md - 69) / 12);
            r = std::pow (2.0, sh / 12);
            out.m = (float) md; out.c = (float) (md + sh); out.tn = (float) tn;
            un = 0;
        }
        else if (++un > 3)
        {
            f = 0; r = 1; st = 0; nh = 0; hasTn = hasSlow = false;
        }
        return out;
    }

    double sr = 48000, ts = 0, f = 0, r = 1, st = 0, tn = 0, slow = 0;
    int tmin = 48, tmax = 533, hop = 256, W = 768, DL = 0, nh = 0, un = 0, pol = 1;
    int64_t n = 0, last = 0, pm = 0;
    bool hasTn = false, hasSlow = false, hasPm = false;
    float ip = 0, op = 0;
    std::array<double, 3> h {};
    std::vector<float> ib, ob, wb, cm;
    TunerParams p;
};
