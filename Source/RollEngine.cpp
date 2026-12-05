#include "RollEngine.h"
#include <cmath>

namespace mroll
{
double totalBeats (const Settings& s)
{
    return 4.0 * juce::jlimit (1, 32, s.bars);
}

double gapBeats (int index)
{
    static const double g[] { 0.0, 0.5, 1.0, 2.0 };
    return g[juce::jlimit (0, 3, index)];
}

static double gapOf (const Settings& s) { return juce::jlimit (0.0, totalBeats (s) * 0.25, s.gap); }
static double revOf (const Settings& s, double total) { return s.reverse ? (total >= 16.0 ? 1.0 : 0.5) : 0.0; }

double rollEnd (const Settings& s)
{
    const double total = totalBeats (s);
    return total - gapOf (s) - revOf (s, total);
}

Line shapeLine (int shape)
{
    switch (shape)
    {
        case Linear: return { { 0.0f, 0.2f }, { 1.0f, 0.8f } };
        case Late:   return { { 0.0f, 0.2f }, { 0.7f, 0.24f }, { 0.9f, 0.55f }, { 1.0f, 0.85f } };
        default:     return { { 0.0f, 0.2f }, { 0.55f, 0.36f }, { 1.0f, 0.85f } };
    }
}

double hitsPerBeat (double y) { return 0.5 * std::pow (32.0, juce::jlimit (0.0, 1.0, y)); }

Line sanitise (const Line& in)
{
    Line l;
    for (auto [x, y] : in)
        if (std::isfinite (x) && std::isfinite (y)) l.push_back ({ juce::jlimit (0.0f, 1.0f, x), juce::jlimit (0.0f, 1.0f, y) });
    if (l.size() < 2) return shapeLine (Expo);
    std::stable_sort (l.begin(), l.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    if (l.size() > 12) l.resize (12);
    l.front().first = 0.0f; l.back().first = 1.0f;
    return l;
}

double lineY (const Line& l, double x)
{
    if (l.empty()) return 0.5;
    if (x <= l.front().first) return l.front().second;
    for (size_t i = 1; i < l.size(); ++i)
        if (x <= l[i].first)
        {
            const double x0 = l[i - 1].first, x1 = l[i].first;
            const double f = x1 > x0 ? (x - x0) / (x1 - x0) : 1.0;
            return l[i - 1].second + (l[i].second - l[i - 1].second) * f;
        }
    return l.back().second;
}

std::vector<Hit> planHits (const Settings& s)
{
    const double total = totalBeats (s);
    // Con REVERSE, el último medio tiempo (1 tiempo en builds de 4 y 8 compases) es el golpe al revés.
    // Con END GAP, el final es silencio. El roll se reparte en lo que queda.
    const double revLen = revOf (s, total);
    const double end = rollEnd (s);
    const Line line = sanitise (s.line.empty() ? shapeLine (Expo) : s.line);
    const double g0 = juce::jlimit (0.05, 1.0, (double) s.gateStart);
    const double g1 = juce::jlimit (0.05, 1.0, (double) s.gateEnd);
    const double pitch = juce::jlimit (0.0, 12.0, (double) s.pitch);
    const double dt = 1.0 / 512.0;

    // LAND: se mide cuántos golpes caben y se ajusta la velocidad (sin tocar la forma de la línea) para que
    // quepa un número exacto: el siguiente golpe cae justo al final del roll. En medio sigue saliéndose del tempo.
    double scale = 1.0;
    if (s.land)
    {
        double phi = 0.0;
        for (double t = 0.0; t < end - 1.0e-9; t += dt)
        {
            const double step = std::min (dt, end - t);
            phi += hitsPerBeat (lineY (line, (t + step * 0.5) / end)) * step;
        }
        if (phi > 0.5) scale = std::ceil (phi - 1.0e-6) / phi;   // nunca más lento que la línea
    }

    // Golpes: se integra la velocidad de la línea. Sin rejilla: cada golpe cae donde lo lleva la aceleración.
    std::vector<double> starts { 0.0 };
    double phase = 0.0;
    for (double t = 0.0; t < end - 1.0e-9; t += dt)
    {
        const double step = std::min (dt, end - t);
        const double r = scale * hitsPerBeat (lineY (line, (t + step * 0.5) / end));
        const double next = phase + r * step;
        if (next >= 1.0)
        {
            const double at = t + step * (1.0 - phase) / (r * step);
            if (at < end - 1.0e-4) starts.push_back (at);
            phase = next - 1.0;
        }
        else phase = next;
    }

    std::vector<Hit> hits;
    for (size_t i = 0; i < starts.size(); ++i)
    {
        Hit h;
        h.beat = starts[i];
        h.len = (i + 1 < starts.size() ? starts[i + 1] : end) - h.beat;
        const double p = h.beat / total;
        h.gate = g0 + (g1 - g0) * p;
        h.semis = pitch * p * p;     // el pitch sube sobre todo al final
        h.rate = scale * hitsPerBeat (lineY (line, h.beat / end));
        hits.push_back (h);
    }
    if (revLen > 0)
    {
        Hit h; h.beat = end; h.len = revLen; h.gate = 1.0; h.semis = pitch; h.rev = true; h.rate = hits.empty() ? 8.0 : hits.back().rate;
        hits.push_back (h);
    }
    return hits;
}

Source prepareSource (const juce::AudioBuffer<float>& in, double sr, double maxSeconds)
{
    Source s; s.sr = sr;
    const int n = in.getNumSamples(), chs = in.getNumChannels();
    if (n <= 0 || chs <= 0) return s;

    float peak = 0.0f;
    for (int ch = 0; ch < chs; ++ch) peak = std::max (peak, in.getMagnitude (ch, 0, n));
    if (peak < 1.0e-5f) return s;

    // Recorta el silencio del principio para que el corte empiece justo en la sílaba (deja 2 ms antes).
    const float thr = peak * 0.03f;
    int first = 0;
    for (; first < n; ++first)
    {
        bool hit = false;
        for (int ch = 0; ch < chs; ++ch) if (std::abs (in.getSample (ch, first)) > thr) { hit = true; break; }
        if (hit) break;
    }
    first = std::max (0, first - (int) (sr * 0.002));
    const int len = std::min (n - first, (int) (sr * maxSeconds));

    s.buf.setSize (2, len);
    for (int ch = 0; ch < 2; ++ch)
        s.buf.copyFrom (ch, 0, in, std::min (ch, chs - 1), first, len);
    s.peak = std::max (s.buf.getMagnitude (0, 0, len), s.buf.getMagnitude (1, 0, len));
    return s;
}

Source slice (const Source& src, float a, float b)
{
    if (! src.valid()) return src;
    const int n = src.buf.getNumSamples();
    a = juce::jlimit (0.0f, 1.0f, a); b = juce::jlimit (0.0f, 1.0f, b);
    if (b < a) std::swap (a, b);
    if (a <= 0.0f && b >= 1.0f) return src;
    const int i0 = juce::jlimit (0, n - 1, (int) std::round (a * n));
    const int len = juce::jlimit (1, n - i0, juce::jmax ((int) (src.sr * 0.005), (int) std::round ((b - a) * n)));
    Source s; s.sr = src.sr;
    s.buf.setSize (2, len);
    for (int ch = 0; ch < 2; ++ch) s.buf.copyFrom (ch, 0, src.buf, ch, i0, len);
    // si el corte empieza a mitad de onda, una entrada de 1 ms para que no haga clic
    const int fade = juce::jmin (len / 4, (int) (src.sr * 0.001));
    for (int ch = 0; ch < 2; ++ch) s.buf.applyGainRamp (ch, 0, fade, 0.0f, 1.0f);
    s.peak = juce::jmax (s.buf.getMagnitude (0, 0, len), s.buf.getMagnitude (1, 0, len));
    return s;
}

// Pasa-bajos TPT de 2 polos (estable al moverlo rápido).
struct LowPass
{
    float ic1 = 0, ic2 = 0;
    float g = 1, k = 1.2f, a1 = 0, a2 = 0, a3 = 0;
    void set (double fc, double sr)
    {
        g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (20.0, sr * 0.45, fc) / sr);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    float process (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        return v2;
    }
};

static float readLinear (const float* d, int n, double pos)
{
    if (pos < 0 || pos >= n - 1) return 0.0f;
    const int i = (int) pos; const float f = (float) (pos - i);
    return d[i] + (d[i + 1] - d[i]) * f;
}

juce::AudioBuffer<float> render (const Source& src, const Settings& s, double bpm, double sr)
{
    bpm = juce::jlimit (40.0, 250.0, bpm);
    const double spb = sr * 60.0 / bpm;
    const double total = totalBeats (s);
    const int N = (int) std::round (total * spb);
    juce::AudioBuffer<float> out (2, std::max (1, N));
    out.clear();
    if (! src.valid()) return out;

    const int srcN = src.buf.getNumSamples();
    const double baseRate = src.sr / sr;
    const int fadeIn = std::max (8, (int) (sr * 0.0015));

    const auto hits = planHits (s);
    const int gapAt = (int) std::round ((total - gapOf (s)) * spb);
    for (size_t hi = 0; hi < hits.size(); ++hi)
    {
        const auto& h = hits[hi];
        const bool lastHit = hi + 1 == hits.size();
        const int start = (int) std::round (h.beat * spb);
        const int stepN = (int) std::round ((h.beat + h.len) * spb) - start;
        int play = std::max (32, std::min (stepN, (int) std::round (stepN * h.gate)));
        // TAIL RING: el último golpe no se corta, suena entero (hasta el final del clip)
        if (s.ring && lastHit && ! h.rev) play = std::max (play, N - start);
        const double rate = baseRate * std::pow (2.0, h.semis / 12.0);
        const int fadeOut = std::max (16, std::min ((int) (sr * 0.005), play / 3));

        if (! h.rev)
        {
            const int avail = (int) std::floor ((srcN - 1) / rate);
            const int n = std::min (play, avail);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float* d = src.buf.getReadPointer (ch);
                float* o = out.getWritePointer (ch);
                for (int i = 0; i < n && start + i < N; ++i)
                {
                    float env = 1.0f;
                    if (i < fadeIn) env = (float) i / (float) fadeIn;
                    const int left = n - i;
                    if (left < fadeOut) env *= (float) left / (float) fadeOut;
                    o[start + i] += env * readLinear (d, srcN, i * rate);
                }
            }
        }
        else
        {
            // Al revés: el trozo suena hacia atrás y termina justo en el drop (el ataque queda al final).
            const int region = std::min (play, (int) std::floor ((srcN - 1) / rate));
            const int off = play - region;
            const int swell = std::max (16, region * 3 / 10);
            const int tail = std::max (16, (int) (sr * 0.002));
            for (int ch = 0; ch < 2; ++ch)
            {
                const float* d = src.buf.getReadPointer (ch);
                float* o = out.getWritePointer (ch);
                for (int i = 0; i < region; ++i)
                {
                    const int w = start + off + i;
                    if (w >= N) break;
                    float env = i < swell ? (float) i / (float) swell : 1.0f;
                    const int left = region - i;
                    if (left < tail) env *= (float) left / (float) tail;
                    o[w] += env * readLinear (d, srcN, (region - 1 - i) * rate);
                }
            }
            // TAIL RING con REVERSE: donde acaba el reverse entra el golpe del derecho y suena entero
            if (s.ring)
            {
                const int at = start + play;
                const int n = std::min (N - at, (int) std::floor ((srcN - 1) / rate));
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float* d = src.buf.getReadPointer (ch);
                    float* o = out.getWritePointer (ch);
                    for (int i = 0; i < n; ++i)
                    {
                        float env = i < fadeIn ? (float) i / (float) fadeIn : 1.0f;
                        const int left = n - i;
                        if (left < fadeIn) env *= (float) left / (float) fadeIn;
                        o[at + i] += env * readLinear (d, srcN, i * rate);
                    }
                }
            }
        }
    }

    // END GAP con TAIL CUT: silencio total desde el hueco hasta el drop (fundido de 3 ms para que no haga clic)
    if (! s.ring && gapAt < N)
    {
        const int fade = std::min (gapAt, (int) (sr * 0.003));
        for (int ch = 0; ch < 2; ++ch)
        {
            out.applyGainRamp (ch, gapAt - fade, fade, 1.0f, 0.0f);
            out.clear (ch, gapAt, N - gapAt);
        }
    }

    // Pasa-bajos que se abre durante el build.
    if (s.filter > 0.001f)
    {
        const double f0 = 20000.0 * std::pow (250.0 / 20000.0, juce::jlimit (0.0, 1.0, (double) s.filter));
        LowPass lp[2];
        for (int i = 0; i < N; i += 32)
        {
            const double p = (double) i / N;
            const double fc = f0 * std::pow (20000.0 / f0, std::pow (p, 1.4));
            for (auto& f : lp) f.set (fc, sr);
            const int m = std::min (32, N - i);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* o = out.getWritePointer (ch, i);
                for (int j = 0; j < m; ++j) o[j] = lp[ch].process (o[j]);
            }
        }
    }

    // Nunca más fuerte que el trozo original.
    const float pk = std::max (out.getMagnitude (0, 0, N), out.getMagnitude (1, 0, N));
    if (pk > src.peak * 0.999f && pk > 0.0f) out.applyGain (src.peak * 0.999f / pk);
    for (int ch = 0; ch < 2; ++ch)
    {
        float* o = out.getWritePointer (ch);
        for (int i = 0; i < N; ++i) if (! std::isfinite (o[i])) o[i] = 0.0f;
    }
    return out;
}

// ------------------------------------------------------------------ sonidos de serie
const char* stockName (int index)
{
    static const char* n[] { "CUSTOM", "SNARE", "CLAP", "KICK", "STAB", "VOX", "BLIP", "LASER", "NOISE" };
    return n[juce::jlimit (0, kStockCount, index)];
}

namespace
{
    struct Rng { juce::uint32 x; float next() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) ((x & 0xffffff) / 8388607.5 - 1.0); } };
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    struct Biquad
    {
        juce::IIRFilter f;
        void bp (double sr, double fc, double q) { f.setCoefficients (juce::IIRCoefficients::makeBandPass (sr, fc, q)); }
        void hp (double sr, double fc) { f.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, fc)); }
        void lp (double sr, double fc, double q = 0.8) { f.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, fc, q)); }
        float run (float v) { return f.processSingleSampleRaw (v); }
    };

    // diente de sierra con poco aliasing (polyBLEP)
    struct Saw
    {
        double ph = 0;
        float next (double hz, double sr)
        {
            const double dt = hz / sr;
            ph += dt; if (ph >= 1.0) ph -= 1.0;
            double v = 2.0 * ph - 1.0;
            if (ph < dt) { const double t = ph / dt; v -= t + t - t * t - 1.0; }
            else if (ph > 1.0 - dt) { const double t = (ph - 1.0) / dt; v -= t * t + t + t + 1.0; }
            return (float) v;
        }
    };
}

juce::AudioBuffer<float> makeStock (int index, double sr)
{
    index = juce::jlimit (1, kStockCount, index);
    static const double lens[] { 0, 0.32, 0.38, 0.45, 0.5, 0.42, 0.14, 0.32, 0.36 };
    const int n = (int) (sr * lens[index]);
    juce::AudioBuffer<float> b (2, n); b.clear();
    Rng rng { 0x9e3779b9u + (juce::uint32) index * 7919u };
    float* L = b.getWritePointer (0);
    float* R = b.getWritePointer (1);

    switch (index)
    {
        case 1:   // SNARE: cuerpo afinado + ruido brillante
        {
            Biquad hp; hp.hp (sr, 1800.0); Biquad bp; bp.bp (sr, 4200.0, 0.7);
            double p1 = 0, p2 = 0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double f1 = 190.0 + 60.0 * std::exp (-t * 60.0);
                p1 += twoPi * f1 / sr; p2 += twoPi * f1 * 1.72 / sr;
                const double body = (std::sin (p1) + 0.5 * std::sin (p2)) * std::exp (-t * 28.0);
                const float nz = rng.next();
                const double snap = (0.6 * hp.run (nz) + 0.5 * bp.run (nz)) * std::exp (-t * 15.0);
                const double v = std::min (1.0, t / 0.0006) * (0.7 * body + 1.1 * snap);
                L[i] = R[i] = (float) v;
            }
            break;
        }
        case 2:   // CLAP: tres golpes de ruido muy juntos y una cola corta
        {
            Biquad bp; bp.bp (sr, 1250.0, 1.1); Biquad hp; hp.hp (sr, 600.0);
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                double env = 0.0;
                for (double o : { 0.0, 0.011, 0.022 }) if (t >= o) env = std::max (env, std::exp (-(t - o) * 180.0));
                if (t >= 0.031) env = std::max (env, 0.75 * std::exp (-(t - 0.031) * 13.0));
                const float v = (float) (env * hp.run (bp.run (rng.next())) * 2.6);
                L[i] = R[i] = v;
            }
            break;
        }
        case 3:   // KICK: seno que cae de tono + clic
        {
            double ph = 0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double f = 48.0 + 110.0 * std::exp (-t * 32.0);
                ph += twoPi * f / sr;
                const double env = std::min (1.0, t / 0.0008) * std::exp (-t * 7.5);
                const double click = std::exp (-t * 900.0) * rng.next() * 0.25;
                L[i] = R[i] = (float) (std::tanh (1.6 * std::sin (ph)) * env + click);
            }
            break;
        }
        case 4:   // STAB: acorde menor 7 de sierras con filtro que se cierra (house)
        {
            const double notes[] { 220.0, 261.63, 329.63, 392.0 };
            Saw sl[4], sr2[4];
            for (int k = 0; k < 4; ++k) { sl[k].ph = 0.13 * k; sr2[k].ph = 0.29 * k + 0.5; }
            Biquad fl, fr;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                if (i % 16 == 0) { const double fc = 650.0 + 4200.0 * std::exp (-t * 15.0); fl.lp (sr, fc, 1.1); fr.lp (sr, fc, 1.1); }
                double vl = 0, vr = 0;
                for (int k = 0; k < 4; ++k) { vl += sl[k].next (notes[k] * 0.998, sr); vr += sr2[k].next (notes[k] * 1.003, sr); }
                const double env = std::min (1.0, t / 0.002) * std::exp (-t * 5.5);
                L[i] = (float) (env * fl.run ((float) (vl * 0.25)));
                R[i] = (float) (env * fr.run ((float) (vr * 0.25)));
            }
            break;
        }
        case 5:   // VOX: "ah" con tres formantes sobre una sierra, con un poco de vibrato
        {
            Saw sw; Biquad f1, f2, f3; f1.bp (sr, 800.0, 6.0); f2.bp (sr, 1150.0, 7.0); f3.bp (sr, 2900.0, 9.0);
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double hz = 196.0 * (1.0 + 0.008 * std::sin (twoPi * 5.5 * t)) * (1.0 + 0.04 * std::exp (-t * 30.0));
                const float x = sw.next (hz, sr) + 0.05f * rng.next();
                const double v = 1.0 * f1.run (x) + 0.6 * f2.run (x) + 0.25 * f3.run (x);
                const double env = std::min (1.0, t / 0.012) * (t < 0.25 ? 1.0 : std::exp (-(t - 0.25) * 22.0));
                L[i] = R[i] = (float) (v * env * 2.2);
            }
            break;
        }
        case 6:   // BLIP: seno agudo cortito
        {
            double ph = 0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                ph += twoPi * (1650.0 + 400.0 * std::exp (-t * 200.0)) / sr;
                const double env = std::min (1.0, t / 0.0008) * std::exp (-t * 38.0);
                L[i] = R[i] = (float) (env * (std::sin (ph) + 0.3 * std::sin (2.0 * ph)));
            }
            break;
        }
        case 7:   // LASER: sierra que cae de 3 kHz a 180 Hz
        {
            Saw sw; Biquad lp;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double hz = 180.0 + 2900.0 * std::exp (-t * 14.0);
                if (i % 16 == 0) lp.lp (sr, juce::jmin (sr * 0.4, hz * 3.0), 2.0);
                const double env = std::min (1.0, t / 0.001) * std::exp (-t * 9.0);
                L[i] = R[i] = (float) (env * lp.run (sw.next (hz, sr)) * 0.9);
            }
            break;
        }
        default:  // NOISE: golpe de ruido con filtro que se abre, algo abierto en estéreo
        {
            Biquad al, ar;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                if (i % 16 == 0) { const double fc = 1200.0 + 9000.0 * (1.0 - std::exp (-t * 18.0)); al.hp (sr, fc * 0.4); ar.hp (sr, fc * 0.45); }
                const double env = std::min (1.0, t / 0.003) * std::exp (-t * 11.0);
                L[i] = (float) (env * al.run (rng.next()));
                R[i] = (float) (env * ar.run (rng.next()));
            }
            break;
        }
    }

    float pk = juce::jmax (b.getMagnitude (0, 0, n), b.getMagnitude (1, 0, n));
    if (pk > 0.0f) b.applyGain (0.8f / pk);
    return b;
}
}
