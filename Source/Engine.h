// HiFi Cabinets - Nostalgic Plugins
// Motor de audio: amplificador, caja, woofer, medio, tweeter y ubicacion.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace hifi
{
constexpr double pi = 3.14159265358979323846;

struct Settings
{
    int amp = 3, tweeter = 2, mid = 0, woofer = 2, box = 1, place = 0;
    double litres = 38.0, volume = 45.0;
    bool ownBox = false;   // usar la medicion cargada por el usuario en lugar de la caja
    bool operator== (const Settings& o) const
    {
        return amp == o.amp && tweeter == o.tweeter && mid == o.mid && woofer == o.woofer && box == o.box && place == o.place
            && std::abs (litres - o.litres) < 1.0e-6 && std::abs (volume - o.volume) < 1.0e-6 && ownBox == o.ownBox;
    }
};

struct Bell { double f, dB, width; };   // width en decadas

struct AmpModel   { double zOut, h2, h3, hf, lf, capacity, knee; };
struct TweeterModel { double hf; int n; Bell b[2]; };
struct MidModel   { int n; Bell b; };
struct WooferModel { double fs, vas, qts, litres, capacity; };
struct PlaceModel { double dB, f; };

// H2 y H3 en dB para un seno que llega justo al limite del amplificador
constexpr AmpModel amps[6] = {
    { 2.60, -28.0, -40.0, 24000.0, 24.0, 34.0,  4.0 },   // valvulas single ended
    { 1.20, -48.0, -33.0, 30000.0, 15.0, 60.0,  6.0 },   // valvulas push-pull
    { 0.05, -72.0, -63.0, 60000.0,  5.0, 90.0, 20.0 },   // transistor
    { 0.15, -54.0, -66.0, 60000.0,  5.0, 65.0, 14.0 },   // clase A
    { 0.30, -40.0, -56.0, 45000.0,  9.0, 85.0, 12.0 },   // hibrido
    { 0.04, -78.0, -70.0, 40000.0,  5.0, 96.0, 30.0 } }; // clase D
constexpr TweeterModel tweeters[4] = {
    { 20000.0, 1, { { 9000.0, -0.8, 0.25 }, {} } },
    { 26000.0, 1, { { 15000.0, 3.2, 0.10 }, {} } },
    { 38000.0, 2, { { 2600.0, -2.0, 0.14 }, { 13000.0, 1.2, 0.25 } } },
    { 15500.0, 2, { { 3200.0, 3.6, 0.24 }, { 8000.0, -1.2, 0.12 } } } };
constexpr MidModel mids[4] = { { 0, {} }, { 1, { 1800.0, 1.2, 0.20 } }, { 1, { 700.0, 0.8, 0.30 } }, { 1, { 1500.0, 2.4, 0.22 } } };
constexpr WooferModel woofers[6] = {
    { 55.0, 12.0, 0.38, 8.0, 18.0 }, { 45.0, 25.0, 0.38, 17.0, 30.0 }, { 36.0, 60.0, 0.38, 38.0, 45.0 },
    { 29.0, 115.0, 0.37, 65.0, 65.0 }, { 25.0, 190.0, 0.37, 105.0, 82.0 }, { 22.0, 310.0, 0.36, 170.0, 96.0 } };
constexpr PlaceModel places[4] = { { 0.0, 200.0 }, { 2.0, 230.0 }, { 4.0, 190.0 }, { 7.0, 170.0 } };

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double magSq (double w) const
    {
        const std::complex<double> z = std::polar (1.0, -w);
        return std::norm ((b0 + z * (b1 + z * b2)) / (1.0 + z * (a1 + z * a2)));
    }
    // H(s) = (B2 s^2 + B1 s + B0) / (A2 s^2 + A1 s + A0), con s normalizada a f0
    static Biquad analog (double B2, double B1, double B0, double A2, double A1, double A0, double f0, double fs)
    {
        const double x = std::min (pi * f0 / fs, 1.45), k = 1.0 / std::tan (x), k2 = k * k;
        const double n = A2 * k2 + A1 * k + A0;
        return { (B2 * k2 + B1 * k + B0) / n, 2.0 * (B0 - B2 * k2) / n, (B2 * k2 - B1 * k + B0) / n,
                 2.0 * (A0 - A2 * k2) / n, (A2 * k2 - A1 * k + A0) / n };
    }
    static Biquad highPass (double f, double q, double fs)  { return analog (1, 0, 0, 1, 1 / q, 1, f, fs); }
    static Biquad highPass1 (double f, double fs)
    {
        const double k = std::tan (pi * f / fs), n = 1.0 / (1.0 + k);
        return { n, -n, 0.0, (k - 1.0) * n, 0.0 };
    }
    static Biquad lowPass (double f, double q, double fs)
    {
        if (f > 0.46 * fs) return {};
        return analog (0, 0, 1, 1, 1 / q, 1, f, fs);
    }
    static Biquad peak (double f, double dB, double widthDecades, double fs)
    {
        if (std::abs (dB) < 1.0e-3 || f > 0.45 * fs) return {};
        const double A = std::pow (10.0, dB / 40.0), oct = 5.5 * widthDecades, al = std::sinh (0.5 * std::log (2.0) * oct);
        return analog (1, 2 * al * A, 1, 1, 2 * al / A, 1, f, fs);
    }
    static Biquad lowShelf (double f, double dB, double fs)
    {
        if (std::abs (dB) < 1.0e-3) return {};
        const double A = std::pow (10.0, dB / 40.0), r = std::sqrt (A), q = 0.62;
        return analog (1, r / q, A, 1, 1 / (r * q), 1 / A, f, fs);
    }
    static Biquad highShelf (double f, double dB, double fs)
    {
        if (std::abs (dB) < 1.0e-3) return {};
        const double A = std::pow (10.0, dB / 40.0), r = std::sqrt (A), q = 0.62;
        return analog (A, r / q, 1, 1 / A, 1 / (r * q), 1, f, fs);
    }
};

// Bass reflex: pasa altos de 4to orden con parametros Thiele-Small, partido en dos secciones
inline std::array<Biquad, 2> reflex (const WooferModel& w, double litres, double fs)
{
    const double al = w.vas / litres, h = std::pow (al, 0.32), h2 = h * h, Q = w.qts, ql = 7.0;
    const double c3 = 1 / Q + h / ql, c2 = (1 + al) + h2 + h / (ql * Q), c1 = h2 / Q + h / ql, c0 = h2;
    using C = std::complex<double>;
    std::array<C, 4> r; C seed (0.4, 0.9); r[0] = 1.0;
    for (int i = 1; i < 4; ++i) r[(size_t) i] = r[(size_t) i - 1] * seed;
    for (int it = 0; it < 80; ++it)
        for (size_t i = 0; i < 4; ++i)
        {
            C d = 1.0; for (size_t j = 0; j < 4; ++j) if (j != i) d *= r[i] - r[j];
            const C s = r[i]; r[i] -= ((((s + c3) * s + c2) * s + c1) * s + c0) / d;
        }
    size_t mate = 1; double best = 1.0e9;    // la pareja conjugada de r[0]
    for (size_t j = 1; j < 4; ++j) { const double e = std::abs (r[j] - std::conj (r[0])); if (e < best) { best = e; mate = j; } }
    std::array<Biquad, 2> out; std::array<C, 4> o; size_t n = 0; o[n++] = r[0]; o[n++] = r[mate];
    for (size_t j = 1; j < 4; ++j) if (j != mate) o[n++] = r[j];
    for (size_t k = 0; k < 2; ++k)
    {
        const double p = -(o[2 * k] + o[2 * k + 1]).real(), q = (o[2 * k] * o[2 * k + 1]).real(), w0 = std::sqrt (std::max (1.0e-9, q));
        out[k] = Biquad::highPass (w.fs * w0, w0 / p, fs);
    }
    return out;
}

inline double softClip (double x, double n) { const double a = std::abs (x); return a < 0.05 ? x : x / std::pow (1.0 + std::pow (a, n), 1.0 / n); }

struct Design
{
    std::array<Biquad, 4> box; int nBox = 0;       // antes del limite del woofer
    std::array<Biquad, 20> rest; int nRest = 0;
    double drive = 1, k2 = 0, k3 = 0, knee = 10;   // amplificador
    double wDrive = 1, lpCoef = 0, norm = 1, fs = 48000;

    void addBox (const Biquad& b)  { box[(size_t) nBox++] = b; }
    void add (const Biquad& b)     { rest[(size_t) nRest++] = b; }

    static Design make (const Settings& s, double fs)
    {
        Design d; d.fs = fs;
        const auto& a = amps[s.amp]; const auto& w = woofers[s.woofer]; const auto& t = tweeters[s.tweeter]; const auto& m = mids[s.mid];
        d.drive = std::pow (10.0, (s.volume - a.capacity) * 0.25 / 20.0);
        d.k2 = 2.0 * std::pow (10.0, a.h2 / 20.0); d.k3 = 4.0 * std::pow (10.0, a.h3 / 20.0); d.knee = a.knee;
        d.lpCoef = 1.0 - std::exp (-2.0 * pi * 120.0 / fs);
        d.add (Biquad::highPass1 (a.lf, fs));
        d.add (Biquad::lowPass (a.hf, 0.7071, fs));
        if (! s.ownBox)
        {
            const double al = w.vas / s.litres; double fc = w.fs * 1.25;
            if (s.box == 0)      { fc = w.fs * std::sqrt (1 + al); d.addBox (Biquad::highPass (fc, w.qts * std::sqrt (1 + al), fs)); }
            else if (s.box == 1) { for (auto& b : reflex (w, s.litres, fs)) d.addBox (b); }
            else if (s.box == 2)
            {
                d.addBox (Biquad::highPass (w.fs * (1 + 0.12 * al), 0.62, fs));
                d.add (Biquad::peak (w.fs * 2, -1.2, 0.09, fs)); d.add (Biquad::peak (w.fs * 4, 0.9, 0.07, fs)); d.add (Biquad::peak (w.fs * 6, -0.6, 0.05, fs));
            }
            else { d.addBox (Biquad::highPass (w.fs, 0.7, fs)); d.addBox (Biquad::highPass1 (170.0, fs)); }
            const double lim = w.capacity * 0.6 + (s.box == 3 ? 0.0 : 12.0);
            d.wDrive = std::pow (10.0, (s.volume - lim) * 0.35 / 20.0);
            for (int i = 0; i < t.n; ++i) d.add (Biquad::peak (t.b[i].f, t.b[i].dB, t.b[i].width, fs));
            d.add (Biquad::lowPass (t.hf, 0.7071, fs));
            if (m.n > 0) d.add (Biquad::peak (m.b.f, m.b.dB, m.b.width, fs));
            else d.add (Biquad::peak (2200.0, -1.1 * std::max (0, s.woofer - 1), 0.20, fs));
            // la impedancia de salida del ampli hace que siga la curva de impedancia de la caja
            const double zo = a.zOut, ref = 20 * std::log10 (6.4 / (6.4 + zo));
            const auto g = [&] (double z) { return 20 * std::log10 (z / (z + zo)) - ref; };
            d.add (Biquad::peak (fc, g (30.0), 0.13, fs)); d.add (Biquad::peak (2200.0, g (18.0), 0.22, fs)); d.add (Biquad::highShelf (9000.0, g (10.2), fs));
        }
        else d.wDrive = 0.0;
        d.add (Biquad::lowShelf (places[s.place].f, places[s.place].dB, fs));
        // iguala el volumen promedio con la mezcla original, para comparar sin enganos
        double sum = 0; int n = 0;
        for (double f = 50.0; f < 12000.0; f *= 1.12, ++n) sum += d.magSq (f);
        d.norm = 1.0 / std::sqrt (std::max (1.0e-6, sum / n));
        return d;
    }
    double magSq (double f) const
    {
        const double w = 2 * pi * f / fs; double m = 1;
        for (int i = 0; i < nBox; ++i) m *= box[(size_t) i].magSq (w);
        for (int i = 0; i < nRest; ++i) m *= rest[(size_t) i].magSq (w);
        return m;
    }
    double magDb (double f) const { return 10 * std::log10 (std::max (1.0e-9, magSq (f))); }
    double ampCurve (double x) const
    {
        const double u = x * drive, c = std::clamp (u, -1.0, 1.0);
        return softClip (u + k2 * c * c - k3 * c * c * c, knee) / drive;
    }
    double wooferCurve (double low) const { return wDrive <= 0 ? low : softClip (low * wDrive, 2.5) / wDrive; }

    struct Tone { double h2, h3, thd; };
    // distorsion de un tono de 100 Hz con el pico pedido
    Tone tone (double peak) const
    {
        constexpr int N = 256; double re[8] {}, im[8] {}; const double lp = 0.768;
        for (int i = 0; i < N; ++i)
        {
            const double ph = 2 * pi * i / N, y0 = ampCurve (peak * std::sin (ph)), y = y0 * (1 - lp) + wooferCurve (y0 * lp);
            for (int k = 1; k < 8; ++k) { re[k] += y * std::cos (k * ph); im[k] += y * std::sin (k * ph); }
        }
        const auto m = [&] (int k) { return std::hypot (re[k], im[k]); }; double s = 0; for (int k = 2; k < 8; ++k) s += m (k) * m (k);
        return { m (2) / m (1), m (3) / m (1), std::sqrt (s) / m (1) };
    }
};

// Un canal de la cadena
struct Channel
{
    std::array<std::array<double, 2>, 24> z {}; double lp = 0;
    void reset() { z = {}; lp = 0; }
    double run (const Biquad& c, double x, size_t i)
    {
        auto& s = z[i]; const double y = c.b0 * x + s[0]; s[0] = c.b1 * x - c.a1 * y + s[1]; s[1] = c.b2 * x - c.a2 * y; return y;
    }
    double process (const Design& d, double x, double& ampPeak, double& wooferPeak)
    {
        ampPeak = std::max (ampPeak, std::abs (x) * d.drive);
        double y = d.ampCurve (x);
        for (int i = 0; i < d.nBox; ++i) y = run (d.box[(size_t) i], y, (size_t) i);
        if (d.wDrive > 0)
        {
            lp += d.lpCoef * (y - lp); wooferPeak = std::max (wooferPeak, std::abs (lp) * d.wDrive);
            y += d.wooferCurve (lp) - lp;
        }
        for (int i = 0; i < d.nRest; ++i) y = run (d.rest[(size_t) i], y, (size_t) (i + 4));
        return y * d.norm;
    }
};
} // namespace hifi
