// Prueba del motor de MINDROLL sin host ni interfaz.
#include "../Source/RollEngine.h"
#include <cstdio>
#include <cmath>

static int fails = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++fails; std::printf ("  FALLO: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;

// "Vocal" de prueba: 100 ms de silencio y luego una sílaba (tono con armónicos y envolvente) de 600 ms.
static juce::AudioBuffer<float> fakeVocal (double sr, float gain)
{
    const int pre = (int) (sr * 0.1), n = (int) (sr * 0.7);
    juce::AudioBuffer<float> b (1, n); b.clear();
    for (int i = pre; i < n; ++i)
    {
        const double t = (i - pre) / sr;
        const double env = std::min (1.0, t / 0.004) * std::exp (-t * 2.5);
        const double v = std::sin (juce::MathConstants<double>::twoPi * 220.0 * t) + 0.5 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t)
                       + 0.25 * std::sin (juce::MathConstants<double>::twoPi * 880.0 * t);
        b.setSample (0, i, (float) (gain * env * v / 1.75));
    }
    return b;
}

int main()
{
    std::printf ("MINDROLL · prueba del motor\n");

    // ---------- plan de golpes (roll continuo, guiado por la línea) ----------
    const int barsList[4] { 1, 2, 4, 8 };
    const char* cn[] { "LINEAR", "EXPO", "LATE" };
    for (int shape = 0; shape < 3; ++shape)
        for (int bars : barsList)
            for (int rev = 0; rev < 2; ++rev)
            {
                mroll::Settings s; s.bars = bars; s.line = mroll::shapeLine (shape); s.reverse = rev; s.gateStart = 0.3f; s.gateEnd = 1.0f; s.pitch = 7;
                const auto h = mroll::planHits (s);
                const double total = mroll::totalBeats (s);
                bool contiguous = true, accel = true, gateUp = true, pitchUp = true;
                for (size_t i = 1; i < h.size(); ++i)
                {
                    if (std::abs (h[i - 1].beat + h[i - 1].len - h[i].beat) > 1e-9) contiguous = false;
                    if (! h[i].rev && i + 1 < h.size() && ! h[i + 1].rev && h[i].len > h[i - 1].len + 1e-6) accel = false;
                    if (! h[i].rev && h[i].gate < h[i - 1].gate - 1e-9) gateUp = false;
                    if (h[i].semis < h[i - 1].semis - 1e-9) pitchUp = false;
                }
                const auto& last = h.back();
                CHECK (h.front().beat == 0.0 && h.front().len > 0.7 && h.front().len <= 1.0, "%s %d compases: no empieza en el tiempo 1 cerca de negras (%.3f)", cn[shape], bars, h.front().len);
                CHECK (contiguous, "%s %d compases rev=%d: huecos o solapes entre golpes", cn[shape], bars, rev);
                CHECK (std::abs (last.beat + last.len - total) < 1e-9, "%s %d compases rev=%d: no termina justo en el drop", cn[shape], bars, rev);
                CHECK (accel, "%s %d compases: los golpes no se aceleran siempre", cn[shape], bars);
                CHECK (gateUp, "%s %d compases: el gate no crece", cn[shape], bars);
                CHECK (pitchUp, "%s %d compases: el pitch baja en algún golpe", cn[shape], bars);
                CHECK (last.rev == (bool) rev, "%s %d compases: el reverse no va en el último golpe", cn[shape], bars);
                const auto& fast = h[h.size() - (rev ? 3 : 2)];
                CHECK (fast.len < 0.2, "%s %d compases: al final no llega a ir rápido (%.3f negras)", cn[shape], bars, fast.len);
            }
    // Sin rejilla: los golpes se van saliendo del tempo poco a poco.
    {
        mroll::Settings s; s.bars = 2; s.line = mroll::shapeLine (mroll::Linear);
        int off = 0, n = 0;
        for (auto& x : mroll::planHits (s)) { ++n; const double g = x.beat * 32.0; if (std::abs (g - std::round (g)) > 0.05) ++off; }
        CHECK (off > n / 2, "el roll sigue pegado a la rejilla (%d de %d fuera)", off, n);
    }
    // La línea manda: plana a 1/8 = un golpe cada media negra; hacia abajo = frena.
    {
        mroll::Settings s; s.bars = 1; s.line = { { 0.0f, 0.4f }, { 1.0f, 0.4f } };
        const auto h = mroll::planHits (s);
        CHECK (h.size() == 8 && std::abs (h[3].beat - 1.5) < 1e-3, "línea plana a 1/8: deberían ser 8 golpes en corcheas (%d)", (int) h.size());
        s.line = { { 0.0f, 0.8f }, { 1.0f, 0.2f } };
        const auto d = mroll::planHits (s);
        CHECK (d.size() > 3 && d[d.size() - 2].len > d[1].len, "una línea que baja debería frenar el roll");
    }
    {
        mroll::Settings a; a.bars = 4; a.line = mroll::shapeLine (mroll::Late);
        mroll::Settings b = a; b.line = mroll::shapeLine (mroll::Linear);
        auto firstFast = [] (const std::vector<mroll::Hit>& h) { for (auto& x : h) if (x.len < 0.13) return x.beat; return 99.0; };
        CHECK (firstFast (mroll::planHits (a)) > firstFast (mroll::planHits (b)), "LATE debería llegar a 1/32 más tarde que LINEAR");
    }
    {
        const auto l = mroll::sanitise ({ { 0.7f, 2.0f }, { 0.2f, -1.0f }, { 0.4f, 0.5f } });
        CHECK (l.size() == 3 && l.front().first == 0.0f && l.back().first == 1.0f && l.back().second == 1.0f && l.front().second == 0.0f, "la línea no se ordena ni se limita bien");
    }

    // ---------- trozo de vocal ----------
    const auto raw = fakeVocal (44100.0, 0.5f);
    const auto src = mroll::prepareSource (raw, 44100.0);
    CHECK (src.valid(), "el trozo de vocal no se carga");
    CHECK (src.buf.getNumSamples() < raw.getNumSamples() - (int) (44100 * 0.09), "no recorta el silencio del principio");
    CHECK (std::abs (src.peak - raw.getMagnitude (0, 0, raw.getNumSamples())) < 1e-4f, "el pico del trozo no cuadra (%.3f)", src.peak);
    {
        juce::AudioBuffer<float> silent (2, 4800); silent.clear();
        CHECK (! mroll::prepareSource (silent, SR).valid(), "un archivo en silencio no debería valer");
    }

    // ---------- render ----------
    const double bpm = 124.0;
    for (int curve = 0; curve < 3; ++curve)
        for (int bars : barsList)
            for (int k = 0; k < 4; ++k)
            {
                mroll::Settings s; s.bars = bars; s.line = mroll::shapeLine (curve);
                s.pitch = (k & 1) ? 12.0f : 0.0f; s.filter = (k & 2) ? 1.0f : 0.0f; s.reverse = k == 3;
                const auto out = mroll::render (src, s, bpm, SR);
                const int N = out.getNumSamples();
                const int expect = (int) std::round (mroll::totalBeats (s) * SR * 60.0 / bpm);
                const float pk = std::max (out.getMagnitude (0, 0, N), out.getMagnitude (1, 0, N));
                bool finite = true;
                for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < N; ++i) if (! std::isfinite (out.getSample (ch, i))) finite = false;
                CHECK (N == expect, "%d compases: el render no dura lo que debe (%d vs %d)", bars, N, expect);
                CHECK (pk <= src.peak + 1e-4f, "curva %d, %d compases, k=%d: más fuerte que el original (%.3f > %.3f)", curve, bars, k, pk, src.peak);
                CHECK (pk > src.peak * 0.2f, "curva %d, %d compases, k=%d: casi no suena (%.3f)", curve, bars, k, pk);
                CHECK (finite, "valores raros (NaN) en el render");
            }

    // Cada golpe suena en su sitio (sin filtro ni pitch): hay señal justo después del inicio del golpe
    // y silencio justo antes cuando el gate es corto.
    {
        mroll::Settings s; s.bars = 2; s.line = mroll::shapeLine (mroll::Linear); s.gateStart = 0.4f; s.gateEnd = 0.4f; s.filter = 0;
        const auto out = mroll::render (src, s, bpm, SR);
        const double spb = SR * 60.0 / bpm;
        int onTime = 0, total = 0;
        for (auto& h : mroll::planHits (s))
        {
            const int st = (int) std::round (h.beat * spb);
            const int a = st + (int) (SR * 0.002), b = st + (int) (SR * 0.004);
            if (b >= out.getNumSamples()) continue;
            ++total;
            const float after = out.getMagnitude (0, a, b - a);
            const float before = st > 64 ? out.getMagnitude (0, st - 48, 32) : 0.0f;
            if (after > 0.02f && before < 0.01f) ++onTime;
        }
        CHECK (onTime == total, "golpes fuera de sitio: %d de %d en su tiempo", onTime, total);
    }

    // Reverse: el último medio tiempo sube hacia el drop (más energía al final que al principio).
    {
        mroll::Settings s; s.bars = 1; s.reverse = true; s.filter = 0;
        const auto out = mroll::render (src, s, bpm, SR);
        const int N = out.getNumSamples(), half = (int) (0.5 * SR * 60.0 / bpm);
        const float early = out.getRMSLevel (0, N - half, half / 3);
        const float late = out.getRMSLevel (0, N - half / 3 - 200, half / 3);
        CHECK (late > early * 1.5f, "el reverse no crece hacia el drop (%.3f vs %.3f)", early, late);
    }

    // Filtro: al principio apaga los agudos, al final está abierto (tono de 2 kHz).
    {
        juce::AudioBuffer<float> hi (1, (int) SR); 
        for (int i = 0; i < hi.getNumSamples(); ++i) hi.setSample (0, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 2000.0 * i / SR));
        const auto hs = mroll::prepareSource (hi, SR);
        mroll::Settings s; s.bars = 4; s.line = mroll::shapeLine (mroll::Linear); s.filter = 1.0f; s.gateStart = s.gateEnd = 1.0f;
        mroll::Settings d = s; d.filter = 0.0f;
        const auto f = mroll::render (hs, s, bpm, SR), o = mroll::render (hs, d, bpm, SR);
        const int beat = (int) (SR * 60.0 / bpm), N = f.getNumSamples();
        const float rf0 = f.getRMSLevel (0, 0, beat / 2), ro0 = o.getRMSLevel (0, 0, beat / 2);
        const float rf1 = f.getRMSLevel (0, N - beat / 2, beat / 2 - 64), ro1 = o.getRMSLevel (0, N - beat / 2, beat / 2 - 64);
        CHECK (rf0 < ro0 * 0.2f, "el filtro no cierra al principio (%.3f vs %.3f)", rf0, ro0);
        CHECK (rf1 > ro1 * 0.7f, "el filtro no se abre al final (%.3f vs %.3f)", rf1, ro1);
    }

    // Recorte del sonido: el trozo es más corto y nunca más fuerte que su propio pico.
    {
        const auto cut = mroll::slice (src, 0.1f, 0.4f);
        CHECK (std::abs (cut.buf.getNumSamples() - (int) std::round (0.3 * src.buf.getNumSamples())) <= 1, "el recorte no tiene el largo elegido");
        mroll::Settings s; s.bars = 3; s.pitch = 12; s.filter = 0;
        const auto out = mroll::render (cut, s, bpm, SR);
        CHECK (out.getNumSamples() == (int) std::round (12 * SR * 60.0 / bpm), "LENGTH 3 compases no dura 3 compases");
        CHECK (std::max (out.getMagnitude (0, 0, out.getNumSamples()), out.getMagnitude (1, 0, out.getNumSamples())) <= cut.peak + 1e-4f, "el recorte suena más fuerte que el trozo");
        CHECK (mroll::slice (src, 0.0f, 1.0f).buf.getNumSamples() == src.buf.getNumSamples(), "sin recorte debería ser el sonido entero");
    }

    // Más BPM = build más corto.
    {
        mroll::Settings s; s.bars = 2;
        CHECK (mroll::render (src, s, 128.0, SR).getNumSamples() < mroll::render (src, s, 120.0, SR).getNumSamples(), "el BPM no cambia la duración");
    }

    // ---------- 0.4: LAND ON DROP ----------
    // Con LAND, el último golpe del roll es un golpe entero (no un trozo cortado): el siguiente caería justo en el drop.
    {
        int fragNoLand = 0, badLand = 0, cases = 0;
        for (int shape = 0; shape < 3; ++shape)
            for (int bars : { 1, 2, 3, 4, 5, 8, 16 })
                for (int gap = 0; gap < 4; ++gap)
                {
                    mroll::Settings s; s.bars = bars; s.line = mroll::shapeLine (shape); s.gap = mroll::gapBeats (gap);
                    s.land = false;
                    const auto a = mroll::planHits (s);
                    s.land = true;
                    const auto b = mroll::planHits (s);
                    ++cases;
                    // fase recorrida en el último golpe (integrando la velocidad real): 1 = golpe entero
                    auto ratio = [&s] (const std::vector<mroll::Hit>& h)
                    {
                        const auto& l = h.back();
                        const auto line = mroll::sanitise (s.line);
                        const double end = mroll::rollEnd (s);
                        const double sc = l.rate / mroll::hitsPerBeat (mroll::lineY (line, l.beat / end));
                        double ph = 0; const int K = 2000;
                        for (int k = 0; k < K; ++k) ph += sc * mroll::hitsPerBeat (mroll::lineY (line, (l.beat + l.len * (k + 0.5) / K) / end)) * l.len / K;
                        return ph;
                    };
                    if (ratio (a) < 0.9) ++fragNoLand;
                    if (std::abs (ratio (b) - 1.0) > 0.03) { ++badLand; std::printf ("    LAND %d comp. gap %d forma %d: último golpe %.3f\n", bars, gap, shape, ratio (b)); }
                    CHECK (std::abs (b.back().beat + b.back().len - mroll::rollEnd (s)) < 1e-9, "LAND: el roll no acaba en su sitio");
                    CHECK (b.front().len <= 1.0 + 1e-9, "LAND no debería frenar el principio (%.3f)", b.front().len);
                }
        CHECK (badLand == 0, "LAND: %d de %d builds no acaban con un golpe entero", badLand, cases);
        CHECK (fragNoLand > 0, "sin LAND debería haber algún build que acaba con un golpe cortado (prueba sin sentido)");
        std::printf ("  LAND: %d builds, sin LAND %d acaban cortados, con LAND 0\n", cases, fragNoLand);
    }

    // ---------- 0.4: END GAP y TAIL ----------
    {
        mroll::Settings s; s.bars = 2; s.filter = 0; s.gap = 1.0;
        CHECK (std::abs (mroll::rollEnd (s) - 7.0) < 1e-9, "END GAP 1/4: el roll debería acabar en el tiempo 7");
        s.reverse = true;
        const auto h = mroll::planHits (s);
        CHECK (h.back().rev && std::abs (h.back().beat + h.back().len - 7.0) < 1e-9, "con REVERSE y END GAP el reverse acaba donde empieza el hueco");
        // fuente larga (1,5 s) para que RING se note
        juce::AudioBuffer<float> longS (1, (int) (SR * 1.5));
        for (int i = 0; i < longS.getNumSamples(); ++i) longS.setSample (0, i, 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * i / SR) * (float) std::exp (-i / SR * 1.5));
        const auto ls = mroll::prepareSource (longS, SR);
        for (int rev = 0; rev < 2; ++rev)
        {
            mroll::Settings c; c.bars = 2; c.filter = 0; c.gap = 1.0; c.reverse = rev; c.ring = false;
            mroll::Settings r = c; r.ring = true;
            const auto oc = mroll::render (ls, c, bpm, SR), orr = mroll::render (ls, r, bpm, SR);
            const int N = oc.getNumSamples(), beat = (int) std::round (SR * 60.0 / bpm), g0 = N - beat + (int) (SR * 0.004);
            const float cutR = oc.getRMSLevel (0, g0, N - g0), ringR = orr.getRMSLevel (0, g0, N - g0);
            CHECK (cutR < 1.0e-6f, "TAIL CUT (rev=%d): el hueco no está en silencio (%.6f)", rev, cutR);
            CHECK (ringR > 0.02f, "TAIL RING (rev=%d): el último golpe no suena en el hueco (%.4f)", rev, ringR);
            const float pk = juce::jmax (orr.getMagnitude (0, 0, N), orr.getMagnitude (1, 0, N));
            CHECK (pk <= ls.peak + 1e-4f, "TAIL RING más fuerte que el sonido (%.3f > %.3f)", pk, ls.peak);
        }
        // el hueco nunca se come más de un cuarto del build
        mroll::Settings t; t.bars = 1; t.gap = 2.0;
        CHECK (mroll::rollEnd (t) >= 3.0 - 1e-9, "END GAP 1/2 en 1 compás se come demasiado");
    }

    // ---------- 0.4: sonidos de serie ----------
    for (int i = 1; i <= mroll::kStockCount; ++i)
    {
        const auto b = mroll::makeStock (i, SR);
        const int n = b.getNumSamples();
        bool finite = true;
        for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < n; ++k) if (! std::isfinite (b.getSample (ch, k))) finite = false;
        const float pk = juce::jmax (b.getMagnitude (0, 0, n), b.getMagnitude (1, 0, n));
        CHECK (finite && std::abs (pk - 0.8f) < 1e-3f, "sonido %s: pico %.3f o valores raros", mroll::stockName (i), pk);
        CHECK (n > SR * 0.1 && n < SR * 1.0, "sonido %s: duración rara", mroll::stockName (i));
        // empieza fuerte (ataque en los primeros 15 ms) y acaba casi en silencio
        const float head = b.getMagnitude (0, 0, (int) (SR * 0.015)), tailM = b.getMagnitude (0, n - (int) (SR * 0.01), (int) (SR * 0.01));
        CHECK (head > 0.3f, "sonido %s: no tiene ataque (%.3f)", mroll::stockName (i), head);
        CHECK (tailM < 0.25f, "sonido %s: se corta de golpe al final (%.3f)", mroll::stockName (i), tailM);
        const auto src2 = mroll::prepareSource (b, SR);
        mroll::Settings s; s.bars = 2; s.gap = 0.5; s.ring = true; s.pitch = 7;
        const auto out = mroll::render (src2, s, 126.0, SR);
        const float opk = juce::jmax (out.getMagnitude (0, 0, out.getNumSamples()), out.getMagnitude (1, 0, out.getNumSamples()));
        CHECK (opk <= src2.peak + 1e-4f && opk > 0.1f, "sonido %s: el build suena raro (%.3f)", mroll::stockName (i), opk);
    }
    CHECK (juce::String (mroll::stockName (0)) == "CUSTOM" && juce::String (mroll::stockName (8)) == "NOISE", "nombres de los sonidos");

    std::printf ("%d comprobaciones, %d fallos\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
