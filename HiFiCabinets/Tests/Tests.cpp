// Pruebas del plugin: respuesta medida contra la curva mostrada, latencia, exportacion, automatizacion y estado.
#include <iostream>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static int fails = 0;
static void check (bool ok, const juce::String& what) { std::cout << (ok ? "ok    " : "FALLA ") << what << std::endl; if (! ok) ++fails; }
static void setp (HiFiProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
using Buf = juce::AudioBuffer<float>;

static Buf process (HiFiProcessor& p, const Buf& in, int block, bool randomBlocks = false, std::function<void (int)> each = {})
{
    Buf out (in); juce::MidiBuffer m; juce::Random r (3);
    for (int i = 0, k = 0; i < out.getNumSamples(); ++k)
    {
        const int n = juce::jmin (out.getNumSamples() - i, randomBlocks ? 1 + r.nextInt (block) : block); if (each) each (k);
        float* c[2] = { out.getWritePointer (0) + i, out.getWritePointer (out.getNumChannels() - 1) + i };
        Buf b (c, out.getNumChannels(), n); p.processBlock (b, m); i += n;
    }
    return out;
}
static Buf sine (double fs, double f, double amp, int n) { Buf b (2, n); for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, (float) (amp * std::sin (2 * hifi::pi * f * i / fs))); return b; }
static double levelAt (const Buf& b, double fs, double f, int from) { double re = 0, im = 0, w = 0; const int n = b.getNumSamples(); for (int i = from; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * hifi::pi * (i - from) / (n - from)), ph = 2 * hifi::pi * f * i / fs; re += h * b.getSample (0, i) * std::cos (ph); im += h * b.getSample (0, i) * std::sin (ph); w += h; } return 2 * std::hypot (re, im) / w; }
static double worstNull (const Buf& a, const Buf& b, int lat, int from) { double e = 0; for (int c = 0; c < 2; ++c) for (int i = from; i < a.getNumSamples(); ++i) e = juce::jmax (e, (double) std::abs (a.getSample (c, i) - (i >= lat ? b.getSample (c, i - lat) : 0.0f))); return e; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; juce::Random rnd (1);
    const auto noise = [&] (int n, float g) { Buf b (2, n); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, g * (rnd.nextFloat() * 2 - 1)); return b; };
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        HiFiProcessor p; p.setRateAndBufferSizeDetails (fs, 512); p.prepareToPlay (fs, 512); const int lat = p.getLatencySamples();
        const auto in = noise ((int) fs / 2, 0.5f);
        setp (p, "on", 0); p.prepareToPlay (fs, 512); check (worstNull (process (p, in, 512, true), in, lat, 0) < 1.0e-9, "original intacta a " + juce::String (fs) + ", latencia " + juce::String (lat) + " muestras");
        setp (p, "on", 1); p.setNonRealtime (true); p.prepareToPlay (fs, 512); check (worstNull (process (p, in, 512), in, lat, 0) < 1.0e-9, "exportacion intacta");
        setp (p, "export", 0); p.prepareToPlay (fs, 512); check (worstNull (process (p, in, 512), in, lat, 0) > 0.01, "exporta con emulacion si se desactiva"); p.setNonRealtime (false);
        double worst = 0, wf = 0; setp (p, "volume", 0);
        for (int cfg = 0; cfg < 8; ++cfg)
        {
            setp (p, "amp", (float) (cfg % 6)); setp (p, "tweeter", (float) (cfg % 4)); setp (p, "mid", (float) ((cfg + 1) % 4)); setp (p, "woofer", (float) (cfg % 6)); setp (p, "box", (float) (cfg % 4)); setp (p, "place", (float) (cfg % 4)); setp (p, "litres", (float) (10 + 23 * cfg));
            const auto d = hifi::Design::make (p.settings(), fs * (fs < 60000 ? 4 : fs < 120000 ? 2 : 1));
            for (double f : { 25.0, 40.0, 63.0, 100.0, 250.0, 1000.0, 2500.0, 6000.0, 12000.0, 18000.0 })
            {
                p.prepareToPlay (fs, 512); const auto o = process (p, sine (fs, f, 0.001, (int) fs), 512);
                const double e = std::abs (juce::Decibels::gainToDecibels (levelAt (o, fs, f, (int) fs / 2) / 0.001) - juce::Decibels::gainToDecibels (d.norm) - d.magDb (f)); if (e > worst) { worst = e; wf = f; }
            }
        }
        check (worst < 0.25, "respuesta medida igual a la curva: error maximo " + juce::String (worst, 3) + " dB en " + juce::String (wf) + " Hz");
    }
    {
        HiFiProcessor p; p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
        for (int a = 0; a < 6; ++a)
        {
            setp (p, "amp", (float) a); setp (p, "woofer", 5); setp (p, "litres", 170); setp (p, "volume", 45); p.prepareToPlay (48000, 256); const auto o = process (p, sine (48000, 1000, 0.5, 48000), 256);
            const double h1 = levelAt (o, 48000, 1000, 24000); std::cout << "      ampli " << a << ": H2 " << juce::String (juce::Decibels::gainToDecibels (levelAt (o, 48000, 2000, 24000) / h1), 1) << " dB, H3 " << juce::String (juce::Decibels::gainToDecibels (levelAt (o, 48000, 3000, 24000) / h1), 1) << " dB\n";
        }
        double al = 0; setp (p, "amp", 0); setp (p, "volume", 80); p.prepareToPlay (48000, 256); const auto o = process (p, sine (48000, 7000, 0.5, 48000), 256); const double h1 = levelAt (o, 48000, 7000, 24000);
        for (double f : { 1000.0, 6000.0, 8000.0, 13000.0, 15000.0, 20000.0 }) al = juce::jmax (al, levelAt (o, 48000, f, 24000) / h1);
        check (al < 0.0006, "aliasing con el ampli recortando: " + juce::String (juce::Decibels::gainToDecibels (al), 1) + " dB");
    }
    {   // automatizacion fuerte: sin saltos ni valores invalidos
        HiFiProcessor p; p.setRateAndBufferSizeDetails (48000, 128); setp (p, "volume", 0); p.prepareToPlay (48000, 128); const char* ids[] = { "amp", "tweeter", "mid", "woofer", "box", "place", "litres", "on" };
        const auto o = process (p, sine (48000, 100, 0.25, 48000 * 6), 128, true, [&] (int k) { if (k % 12 == 0) { const char* id = ids[rnd.nextInt (8)]; auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (rnd.nextFloat()); } });
        double jump = 0, peak = 0; bool fin = true; for (int i = 2; i < o.getNumSamples(); ++i) { const double a = o.getSample (0, i), d2 = a - 2 * o.getSample (0, i - 1) + o.getSample (0, i - 2); fin &= std::isfinite (a); jump = juce::jmax (jump, std::abs (d2)); peak = juce::jmax (peak, std::abs (a)); }
        check (fin && jump < 0.004 && peak < 2.0, "automatizacion sin clics: salto " + juce::String (jump, 5) + ", pico " + juce::String (peak, 2));
        auto bad = noise (4800, 0.5f); bad.setSample (0, 100, std::numeric_limits<float>::quiet_NaN()); bad.setSample (1, 200, std::numeric_limits<float>::infinity()); setp (p, "on", 1); setp (p, "volume", 100); auto r = process (p, bad, 128); r = process (p, noise (9600, 1.0f), 128);
        bool ok = true; double e = 0; for (int i = 0; i < 9600; ++i) { ok &= std::isfinite (r.getSample (0, i)); e += std::abs (r.getSample (0, i)); } check (ok && e > 1, "se recupera de una senal invalida");
        auto big = process (p, noise (5000, 0.3f), 5000); check (std::isfinite (big.getSample (0, 4999)), "bloque mayor al anunciado");
    }
    {   // mono y 64 bits
        HiFiProcessor p; juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::mono()); l.outputBuses.add (juce::AudioChannelSet::mono()); check (p.setBusesLayout (l), "acepta mono"); p.prepareToPlay (48000, 512);
        Buf m (1, 48000); m.copyFrom (0, 0, sine (48000, 500, 0.1, 48000), 0, 0, 48000); Buf o (m); juce::MidiBuffer mb; for (int i = 0; i + 512 <= 48000; i += 512) { float* c[] = { o.getWritePointer (0) + i }; Buf b (c, 1, 512); p.processBlock (b, mb); } check (levelAt (o, 48000, 500, 24000) > 0.05, "suena en mono");
        HiFiProcessor q; q.setProcessingPrecision (juce::AudioProcessor::doublePrecision); q.prepareToPlay (48000, 512); juce::AudioBuffer<double> d (2, 512); d.clear(); d.setSample (0, 0, 0.5); q.processBlock (d, mb); check (std::isfinite (d.getSample (0, 511)), "64 bits");
    }
    {   // mediciones y estado
        juce::String t ("* REW\n* Freq(Hz) SPL(dB)\n"); for (double f = 20; f < 20000; f *= 1.03) t << juce::String (f, 2) << " " << juce::String (80.0 + 5.0 * std::exp (-std::pow (std::log2 (f / 3000.0) / 0.7, 2)), 2) << " 0.0\n";
        HiFiProcessor p; check (! p.loadCurve (true, "hola\n1 2\n"), "rechaza un archivo que no sirve"); check (p.loadCurve (true, t) && p.loadCurve (false, t.replaceCharacter ('.', ',').replaceCharacter (' ', '\t')), "lee mediciones con punto y con coma decimal");
        setp (p, "fix", 1); setp (p, "on", 0); setp (p, "woofer", 4); setp (p, "litres", 77); p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);
        const auto gain = [&] (double f) { process (p, sine (48000, f, 0.01, 24000), 512); juce::Thread::sleep (300); return juce::Decibels::gainToDecibels (levelAt (process (p, sine (48000, f, 0.01, 48000), 512), 48000, f, 24000) / 0.01); };
        const double c3 = gain (3000), c200 = gain (200); check (std::abs (c3 - c200 + 5.0) < 0.6, "corrige los monitores: " + juce::String (c3 - c200, 2) + " dB en 3 kHz para un pico de +5");
        setp (p, "on", 1); setp (p, "own", 1); setp (p, "fix", 0); setp (p, "volume", 0); setp (p, "amp", 2); const double o3 = gain (3000) - gain (200); check (std::abs (o3 - 5.0) < 0.6, "suena la caja medida: " + juce::String (o3, 2) + " dB");
        juce::MemoryBlock mb; p.getStateInformation (mb); HiFiProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); const auto s = q.settings(); check (s == p.settings() && q.hasCurve (true) && q.hasCurve (false) && s.ownBox, "guarda y recupera el proyecto"); q.setStateInformation ("basura", 6);
    }
    {   // rendimiento
        HiFiProcessor p; p.prepareToPlay (48000, 256); const auto in = noise (48000 * 20, 0.3f); const auto t0 = juce::Time::getMillisecondCounterHiRes(); process (p, in, 256); std::cout << "      uso de un nucleo: " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 200.0, 2) << " %" << std::endl;
    }
    if (argc > 1)
    {   // imagenes de la interfaz con senal
        HiFiProcessor p; p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256); juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (argv[1]))); Buf song (2, 48000 * 3); rd->read (&song, 0, song.getNumSamples(), 48000 * 9, true, true);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto* pan = ed->getChildComponent (0);
        const auto shot = [&] (const char* name, int tab, float scale) { juce::Array<FlatButton*> tabs; for (auto* c : pan->getChildren()) if (auto* b = dynamic_cast<FlatButton*> (c)) if (b->kind == FlatButton::Kind::tab) tabs.add (b); tabs[tab]->onClick(); for (int i = 0; i < 40; ++i) { Buf b (2, 1600); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, song, c, (i * 1600) % (48000 * 3 - 1600), 1600); process (p, b, 256); juce::MessageManager::getInstance()->runDispatchLoopUntil (35); }
            auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale); juce::FileOutputStream f (juce::File (argv[2]).getChildFile (name)); f.setPosition (0); f.truncate(); juce::PNGImageFormat().writeImageToStream (im, f); };
        shot ("ui0.png", 0, 1.0f); shot ("ui4.png", 4, 1.0f); setp (p, "amp", 0); setp (p, "volume", 85); shot ("ui1.png", 1, 1.0f); shot ("ui5.png", 5, 1.0f); setp (p, "on", 0); shot ("ui3.png", 3, 1.0f);
        setp (p, "on", 1); setp (p, "woofer", 4); setp (p, "box", 1); shot ("ui_grave.png", 3, 1.0f);
        { const auto now = juce::Time::getCurrentTime(); const juce::Point<float> at (500, 326); pan->mouseDown ({ juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0, 0, 0, 0, 0, pan, pan, now, at, now, 1, false }); } shot ("ui_oculto.png", 3, 1.0f);
        setp (p, "box", 0); setp (p, "woofer", 0); shot ("ui_agudo.png", 3, 1.0f); setp (p, "box", 1); setp (p, "woofer", 4); shot ("ui_vuelve.png", 3, 1.0f);
        ed->setSize (720, 468); shot ("uis.png", 2, 1.0f);
    }
    std::cout << (fails == 0 ? "TODO BIEN" : juce::String (fails) + " fallas") << std::endl; return fails;
}
