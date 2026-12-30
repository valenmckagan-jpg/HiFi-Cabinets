// Puente entre relojes distintos, medicion de latencia y barrido de respuesta.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

// Une la captura de Windows con la placa: cambia de muestreo y absorbe la deriva entre los dos relojes.
class ClockBridge
{
public:
    void reset (double targetRate) { const juce::SpinLock::ScopedLockType sl (lock); dst = targetRate; extra = 0; clear(); }
    void write (const float* s, int n, double rate)
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (! juce::approximatelyEqual (rate, src)) { src = rate; clear(); }
        for (int i = 0; i < n; ++i) { ring[(size_t) (w & mask)] = { s[2 * i], s[2 * i + 1] }; ++w; }
        if (w - (juce::int64) r > size - 64) clear();
    }
    void read (float* l, float* rr, int n)
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        juce::FloatVectorOperations::clear (l, n); juce::FloatVectorOperations::clear (rr, n); if (! sl.isLocked() || src <= 0 || dst <= 0) return;
        const double base = src / dst, target = juce::jmax ((0.045 + extra) * src, 2.0 * n * base + 0.02 * src);
        if (! primed) { if ((double) w < r + target + taps) return; r = (double) w - target; primed = true; gain = 0; smooth = target; }
        if (! juce::approximatelyEqual (base, tableFor)) makeTable (base);
        smooth += ((double) w - r - target - (smooth - target)) * 0.02;                 // llenado promedio
        const double ratio = base * (1.0 + juce::jlimit (-0.004, 0.004, (smooth - target) / src * 0.25));
        for (int i = 0; i < n; ++i)
        {
            const auto k = (juce::int64) r; if (k + taps / 2 + 1 >= w) { primed = false; extra = juce::jmin (0.1, extra + 0.015); break; }   // se quedo sin datos: vuelve a llenar, con mas margen
            const double fr = (r - (double) k) * phases; const int p = (int) fr; const float t = (float) (fr - p); const float *a = &table[(size_t) (p * taps)], *b = a + taps; float x = 0, y = 0;
            for (int j = 0; j < taps; ++j) { const float c = a[j] + (b[j] - a[j]) * t; const auto& s = ring[(size_t) ((k + j - taps / 2 + 1) & mask)]; x += c * s.first; y += c * s.second; }
            gain = juce::jmin (1.0f, gain + 0.002f); l[i] = x * gain; rr[i] = y * gain; r += ratio;
        }
    }
    double delayMs() const { return src > 0 ? 1000.0 * (smooth / src) : 0.0; }

private:
    void clear() { w = taps; r = taps; primed = false; std::fill (ring.begin(), ring.end(), std::pair (0.0f, 0.0f)); }
    void makeTable (double base)
    {
        tableFor = base; const double fc = juce::jmin (1.0, 1.0 / base) * 0.97;
        for (int p = 0; p <= phases; ++p)
        {
            double sum = 0; for (int j = 0; j < taps; ++j) { const double x = j - taps / 2 + 1 - (double) p / phases, h = taps * 0.5, u = x / h, win = std::abs (u) >= 1 ? 0 : 0.42 + 0.5 * std::cos (juce::MathConstants<double>::pi * u) + 0.08 * std::cos (2 * juce::MathConstants<double>::pi * u), a = juce::MathConstants<double>::pi * x * fc; const double v = (std::abs (a) < 1e-9 ? 1.0 : std::sin (a) / a) * win; table[(size_t) (p * taps + j)] = (float) v; sum += v; }
            for (int j = 0; j < taps; ++j) table[(size_t) (p * taps + j)] /= (float) sum;
        }
    }
    static constexpr int size = 1 << 16, mask = size - 1, taps = 48, phases = 256;
    std::vector<std::pair<float, float>> ring = std::vector<std::pair<float, float>> ((size_t) size);
    std::vector<float> table = std::vector<float> ((size_t) ((phases + 1) * taps));
    juce::SpinLock lock; juce::int64 w = taps; double r = taps, src = 0, dst = 0, smooth = 0, tableFor = 0, extra = 0; float gain = 0; bool primed = false;
};

namespace measure
{
inline std::vector<float> sweep (double fs, double f0, double f1, double seconds, float level)
{
    const int n = (int) (fs * seconds); std::vector<float> s ((size_t) n); const double k = std::log (f1 / f0);
    for (int i = 0; i < n; ++i) { const double t = (double) i / n, fade = juce::jmin (1.0, i / (0.02 * fs), (n - 1 - i) / (0.005 * fs)); s[(size_t) i] = (float) (level * fade * std::sin (2 * juce::MathConstants<double>::pi * f0 * seconds / k * (std::exp (k * t) - 1))); }
    return s;
}
using Cx = juce::dsp::Complex<float>;
inline std::vector<Cx> spectrum (const std::vector<float>& x, int order) { const size_t N = (size_t) 1 << order; std::vector<Cx> a (N), b (N); for (size_t i = 0; i < juce::jmin (N, x.size()); ++i) a[i] = x[i]; juce::dsp::FFT (order).perform (a.data(), b.data(), false); return b; }

// Muestras entre lo que se envio y lo que volvio; -1 si no se reconoce la senal
inline int delay (const std::vector<float>& sent, const std::vector<float>& got)
{
    int order = 1; while (((size_t) 1 << order) < sent.size() + got.size()) ++order;
    auto a = spectrum (sent, order), b = spectrum (got, order), c = a; for (size_t i = 0; i < a.size(); ++i) c[i] = b[i] * std::conj (a[i]);
    juce::dsp::FFT (order).perform (c.data(), a.data(), true);
    const int n = (int) got.size(); int best = 0; double pk = 0, sum = 0; for (int i = 0; i < n; ++i) { const double v = std::abs (a[(size_t) i].real()); sum += v; if (v > pk) { pk = v; best = i; } }
    double e = 0, g = 0; for (auto v : sent) e += v * v; for (size_t i = 0; i < sent.size() && (size_t) best + i < got.size(); ++i) g += got[(size_t) best + i] * got[(size_t) best + i];
    if (pk < 25.0 * sum / n || pk < 0.35 * std::sqrt (e * g) || g < 1.0e-6 * e) return -1;
    return best;
}

struct Response { juce::String text, error; };
// Respuesta en frecuencia a partir de un barrido grabado con el microfono
inline Response response (const std::vector<float>& sent, const std::vector<float>& got, double fs)
{
    float peak = 0; for (auto v : got) peak = juce::jmax (peak, std::abs (v));
    if (peak > 0.985f) return { {}, "satura" };
    int order = 1; while (((size_t) 1 << order) < sent.size() + got.size()) ++order;
    auto a = spectrum (sent, order), b = spectrum (got, order); double mx = 0; for (auto& v : a) mx = juce::jmax (mx, (double) std::norm (v));
    const auto N = a.size(); std::vector<Cx> h (N), ir (N); for (size_t i = 0; i < N; ++i) h[i] = b[i] * std::conj (a[i]) / (float) (std::norm (a[i]) + mx * 1.0e-7);
    juce::dsp::FFT (order).perform (h.data(), ir.data(), true);
    size_t best = 0; double pk = 0, tail = 0; for (size_t i = 0; i < got.size(); ++i) if (std::norm (ir[i]) > pk) { pk = std::norm (ir[i]); best = i; }
    const auto half = (size_t) (fs * 0.4); size_t cnt = 0; for (size_t i = best + half; i < got.size(); i += 7, ++cnt) tail += std::norm (ir[i]);
    if (cnt == 0 || pk < 2000.0 * tail / (double) cnt) return { {}, "debil" };
    const int pre = (int) (fs * 0.004), len = (int) (fs * 0.35); std::vector<float> w ((size_t) (pre + len));
    for (int i = -pre; i < len; ++i) { const double t = i < 0 ? 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * i / pre) : 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * i / len); w[(size_t) (i + pre)] = (float) (t * ir[(best + N + (size_t) (i + (int) N)) % N].real()); }
    const int o2 = fs > 100000 ? 17 : 16; auto H = spectrum (w, o2); const double bin = fs / (double) ((size_t) 1 << o2); Response r;
    for (double f = 20; f <= juce::jmin (20000.0, fs * 0.45); f *= 1.0293)            // 1/24 de octava, promediando potencia
    {
        const int i0 = juce::jmax (1, (int) (f / 1.03 / bin)), i1 = juce::jmax (i0 + 1, (int) (f * 1.03 / bin)); double p = 0; for (int i = i0; i <= i1; ++i) p += std::norm (H[(size_t) i]);
        r.text << juce::String (f, 2) << "\t" << juce::String (10 * std::log10 (p / (i1 - i0 + 1) + 1e-20), 2) << "\n";
    }
    return r;
}
}
