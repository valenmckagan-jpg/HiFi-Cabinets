// Lectura de mediciones (texto con frecuencia y dB, como exporta REW) y filtro de fase minima.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>

struct Curve
{
    std::vector<double> logF, dB;
    bool valid() const { return logF.size() >= 8; }

    static Curve parse (const juce::String& text)
    {
        std::vector<std::pair<double, double>> p;
        for (auto line : juce::StringArray::fromLines (text))
        {
            line = line.trim();
            if (line.isEmpty() || ! juce::CharacterFunctions::isDigit (line[0])) continue;
            // con tabulador, espacio o punto y coma, la coma es decimal; si no, separa columnas
            if (line.containsAnyOf ("\t; ") && ! line.containsChar ('.')) line = line.replaceCharacter (',', '.');
            juce::StringArray t; t.addTokens (line, "\t ;,", ""); t.removeEmptyStrings();
            if (t.size() < 2) continue;
            const double f = t[0].getDoubleValue(), d = t[1].getDoubleValue();
            if (f >= 5.0 && f <= 96000.0 && std::isfinite (d) && std::abs (d) < 300.0) p.emplace_back (std::log10 (f), d);
        }
        std::stable_sort (p.begin(), p.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        Curve c;
        for (auto& q : p) if (c.logF.empty() || q.first > c.logF.back() + 1.0e-6) { c.logF.push_back (q.first); c.dB.push_back (q.second); }
        if (! c.valid() || c.logF.front() > std::log10 (200.0) || c.logF.back() < std::log10 (5000.0)) return {};
        c.smooth (1.0 / 6.0);
        double sum = 0; int n = 0;                       // 0 dB = promedio entre 300 Hz y 3 kHz
        for (double f = 300.0; f < 3000.0; f *= 1.05, ++n) sum += c.at (f);
        for (auto& d : c.dB) d -= sum / n;
        return c;
    }
    double at (double f) const
    {
        const double x = std::log10 (std::max (1.0, f));
        if (x <= logF.front()) return dB.front();
        if (x >= logF.back()) return dB.back();
        const auto i = (size_t) (std::upper_bound (logF.begin(), logF.end(), x) - logF.begin());
        return dB[i - 1] + (dB[i] - dB[i - 1]) * (x - logF[i - 1]) / (logF[i] - logF[i - 1]);
    }
    void smooth (double octaves)
    {
        Curve s; const double h = octaves * std::log10 (2.0) * 0.5;
        for (double x = std::max (logF.front(), std::log10 (10.0)); x <= logF.back(); x += h * 0.5)
        {
            double sum = 0; for (int k = -4; k <= 4; ++k) sum += at (std::pow (10.0, x + h * k / 4.0));
            s.logF.push_back (x); s.dB.push_back (sum / 9.0);
        }
        *this = s;
    }
    // Correccion de los monitores: invierte la curva con limites prudentes
    double correction (double f) const
    {
        const double lo = juce::jlimit (0.0, 1.0, std::log2 (std::max (1.0, f) / 28.0)), hi = juce::jlimit (0.0, 1.0, std::log2 (20000.0 / std::max (1.0, f)) * 2.0);
        return juce::jlimit (-12.0, 6.0, -at (f)) * lo * hi;
    }
};

// Respuesta al impulso de fase minima a partir de una curva en dB
template <typename Fn>
juce::AudioBuffer<float> minimumPhase (Fn&& dBAt, double fs)
{
    const int order = fs > 100000.0 ? 16 : (fs > 50000.0 ? 15 : 14), N = 1 << order, len = N / 2;
    juce::dsp::FFT fft (order); std::vector<juce::dsp::Complex<float>> a ((size_t) N), b ((size_t) N);
    for (int k = 0; k <= N / 2; ++k)
    {
        const float v = (float) (dBAt (juce::jmax (1.0, k * fs / N)) * 0.11512925464970229);
        a[(size_t) k] = v; if (k > 0 && k < N / 2) a[(size_t) (N - k)] = v;
    }
    fft.perform (a.data(), b.data(), true);
    for (int k = 1; k < N / 2; ++k) { b[(size_t) k] *= 2.0f; b[(size_t) (N - k)] = 0.0f; }
    fft.perform (b.data(), a.data(), false);
    for (auto& c : a) c = std::exp (c);
    fft.perform (a.data(), b.data(), true);
    juce::AudioBuffer<float> ir (1, len);
    for (int i = 0; i < len; ++i) ir.setSample (0, i, b[(size_t) i].real() * (i < len * 3 / 4 ? 1.0f : (float) (len - i) / (float) (len / 4)));
    return ir;
}
