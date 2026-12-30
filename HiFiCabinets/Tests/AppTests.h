// Pruebas de la aplicacion con una placa simulada (se incluye desde App/Main.cpp)
#include <iostream>
static int fails = 0;
static void check (bool ok, const juce::String& t) { std::cout << (ok ? "ok    " : "FALLA ") << t << std::endl; if (! ok) ++fails; }
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; const double pi = juce::MathConstants<double>::pi; juce::Random rnd (5);
    for (auto [src, dst, drift] : { std::tuple (44100.0, 48000.0, 1.0002), std::tuple (48000.0, 48000.0, 0.9997), std::tuple (96000.0, 44100.0, 1.0001), std::tuple (48000.0, 192000.0, 1.0003) })
    {   // reloj de origen con deriva y paquetes irregulares
        ClockBridge b; b.reset (dst); double srcPos = 0, need = 0; std::vector<float> out, pkt; const int N = 256; juce::int64 si = 0; std::vector<float> l (N), r (N);
        for (int k = 0; k < (int) (dst * 20 / N); ++k) { need += N / dst * src * drift; if (rnd.nextFloat() < 0.6f || need > 3000) { const int n = (int) need; need -= n; pkt.resize ((size_t) n * 2); for (int i = 0; i < n; ++i, ++si) pkt[(size_t) i * 2] = pkt[(size_t) i * 2 + 1] = (float) (0.5 * std::sin (2 * pi * 1000 * (double) si / src)); b.write (pkt.data(), n, src); } b.read (l.data(), r.data(), N); out.insert (out.end(), l.begin(), l.end()); }
        juce::ignoreUnused (srcPos); double err = 0; const double w = 2 * pi * 1000 / dst; int zeros = 0; const int from = (int) (dst * 8);
        for (int i = from; i < (int) out.size() - 1; ++i) { const double e = out[(size_t) i + 1] - 2 * std::cos (w) * out[(size_t) i] + out[(size_t) i - 1]; err = juce::jmax (err, std::abs (e) / (w * w)); zeros += out[(size_t) i] == 0.0f && out[(size_t) i - 1] == 0.0f; }
        check (zeros == 0 && err < 0.02, "puente " + juce::String (src) + " a " + juce::String (dst) + " con deriva: error " + juce::String (err, 4) + ", cortes " + juce::String (zeros));
    }
    AppEngine e; const int N = 256; double fs = 48000; e.prepare (fs, N); e.live = true; const int cable = 731; std::vector<float> wire ((size_t) cable, 0.0f); size_t wp = 0; float gain = 0.5f; std::function<float (float)> room = [] (float x) { return x; };
    juce::AudioBuffer<float> in (4, N), out (2, N); juce::AudioIODeviceCallbackContext ctx;
    const auto pump = [&] (int blocks, bool loop) { for (int k = 0; k < blocks; ++k) { in.clear(); if (loop) for (int i = 0; i < N; ++i) in.setSample (2, i, wire[(wp + (size_t) i) % wire.size()] * gain + 0.0005f * (rnd.nextFloat() - 0.5f)); else for (int i = 0; i < N; ++i) for (int c = 0; c < 2; ++c) in.setSample (c, i, 0.25f * (float) std::sin (2 * pi * 1000 * (k * N + i) / fs)); e.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 4, out.getArrayOfWritePointers(), 2, N, ctx); if (loop) { for (int i = 0; i < N; ++i) wire[(wp + (size_t) i) % wire.size()] = room (out.getSample (0, i)); wp = (wp + N) % wire.size(); } } };
    e.setMode (AppEngine::inputs); e.channel = 0; pump (400, false); check (std::abs (e.peak[0] - 0.25f) < 0.003f && std::abs (std::sqrt (e.rms[0].load()) - 0.1768f) < 0.003f, "nivel de las entradas: pico " + juce::String (e.peak[0].load(), 3)); check (out.getMagnitude (0, N) == 0.0f, "sin monitoreo no sale nada"); e.monitor = true; pump (400, false); check (out.getMagnitude (0, N) > 0.1f, "con monitoreo se escucha por el equipo"); e.monitor = false;
    e.channel = 2; e.stereo = false; e.play (measure::sweep (fs, 300, 9000, 0.25, 0.25f), 0.6); while (e.busy()) pump (1, true); const int d = measure::delay (e.sent, e.got); check (d == cable, "latencia medida: " + juce::String (d) + " de " + juce::String (cable));
    gain = 0; e.play (measure::sweep (fs, 300, 9000, 0.25, 0.25f), 0.6); while (e.busy()) pump (1, true); check (measure::delay (e.sent, e.got) == -1, "sin cable lo reconoce");
    { gain = 0.4f; auto bq = hifi::Biquad::peak (3000, 6, 0.1, fs); auto z = std::make_shared<std::array<double, 2>> (); (*z) = { 0, 0 }; room = [bq, z] (float x) { const double y = bq.b0 * x + (*z)[0]; (*z)[0] = bq.b1 * x - bq.a1 * y + (*z)[1]; (*z)[1] = bq.b2 * x - bq.a2 * y; return (float) y; };
      e.play (measure::sweep (fs, 20, 20000, 5, 0.35f), 1.5); while (e.busy()) pump (1, true); const auto r = measure::response (e.sent, e.got, fs); const auto c = Curve::parse (r.text); double w = 0; if (c.valid()) for (double f = 40; f < 16000; f *= 1.2) w = juce::jmax (w, std::abs ((c.at (f) - c.at (300)) - 10 * std::log10 (bq.magSq (2 * pi * f / fs) / bq.magSq (2 * pi * 300 / fs)))); check (c.valid() && w < 0.7, "barrido con microfono: error maximo " + juce::String (w, 2) + " dB"); check (e.proc.loadCurve (true, r.text), "la medicion se carga como correccion");
      gain = 6; e.play (measure::sweep (fs, 20, 20000, 5, 0.35f), 1.5); while (e.busy()) pump (1, true); auto g = e.got; for (auto& v : g) v = juce::jlimit (-1.0f, 1.0f, v); check (measure::response (e.sent, g, fs).error == "satura", "avisa si satura"); }
    if (argc > 1) { room = [] (float x) { return x; }; const auto shot = [&] (juce::Component& c, const char* n) { for (int i = 0; i < 30; ++i) { pump (7, false); juce::MessageManager::getInstance()->runDispatchLoopUntil (30); } auto im = c.createComponentSnapshot (c.getLocalBounds()); juce::FileOutputStream f (juce::File (argv[1]).getChildFile (n)); f.setPosition (0); f.truncate(); juce::PNGImageFormat().writeImageToStream (im, f); };
        e.channel = 0; e.stereo = true; e.simulatedInputs = 4; Shell s (e); shot (s, "app0.png"); s.show (true); shot (s, "app1.png"); }
    std::cout << (fails == 0 ? "TODO BIEN" : juce::String (fails) + " fallas") << std::endl; return fails;
}
