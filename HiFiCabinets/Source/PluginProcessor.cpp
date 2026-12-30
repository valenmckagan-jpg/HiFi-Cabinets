#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto u8 = [] (const char* s) { return String (CharPointer_UTF8 (s)); };
    const auto id = [] (const char* s) { return ParameterID (s, 1); };
    const auto choice = [&] (const char* pid, const char* name, std::initializer_list<const char*> o, int def)
    {
        StringArray a; for (auto* s : o) a.add (u8 (s));
        l.add (std::make_unique<AudioParameterChoice> (id (pid), u8 (name), a, def));
    };
    l.add (std::make_unique<AudioParameterBool> (id ("on"), u8 ("Emulación"), true));
    choice ("amp", "Amplificador", { "Válvulas single ended", "Válvulas push-pull", "Transistor", "Clase A", "Híbrido", "Clase D" }, 3);
    choice ("tweeter", "Tweeter", { "Domo de seda", "Domo metálico", "Cinta", "Bocina" }, 2);
    choice ("mid", "Medio", { "Sin medio", "Cono de 3\"", "Cono de 5\"", "Domo medio" }, 0);
    choice ("woofer", "Woofer", { "5\"", "6.5\"", "8\"", "10\"", "12\"", "15\"" }, 2);
    choice ("box", "Caja de resonancia", { "Sellada", "Bass reflex", "Línea de transmisión", "Abierta" }, 1);
    choice ("place", "Ubicación", { "Libre", "Estante", "Pared", "Rincón" }, 0);
    l.add (std::make_unique<AudioParameterFloat> (id ("litres"), u8 ("Tamaño de la caja"), NormalisableRange<float> (4.0f, 200.0f, 1.0f), 38.0f, AudioParameterFloatAttributes().withLabel ("L")));
    l.add (std::make_unique<AudioParameterFloat> (id ("volume"), "Volumen de escucha", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 45.0f, AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterBool> (id ("fix"), "Corregir monitores", false));
    l.add (std::make_unique<AudioParameterBool> (id ("export"), "Apagar al exportar", true));
    l.add (std::make_unique<AudioParameterBool> (id ("own"), "Usar mi caja", false));
    return l;
}

HiFiProcessor::HiFiProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "HiFiCabinets", makeLayout()), ringIn ((size_t) ringSize), ringOut ((size_t) ringSize)
{
    const auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pOn = p ("on"); pAmp = p ("amp"); pTw = p ("tweeter"); pMid = p ("mid"); pWf = p ("woofer"); pBox = p ("box"); pPlace = p ("place");
    pLit = p ("litres"); pVol = p ("volume"); pFix = p ("fix"); pExport = p ("export"); pOwn = p ("own");
}

bool HiFiProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == l.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
}

hifi::Settings HiFiProcessor::settings() const
{
    hifi::Settings s;
    s.amp = juce::jlimit (0, 5, (int) pAmp->load()); s.tweeter = juce::jlimit (0, 3, (int) pTw->load()); s.mid = juce::jlimit (0, 3, (int) pMid->load());
    s.woofer = juce::jlimit (0, 5, (int) pWf->load()); s.box = juce::jlimit (0, 3, (int) pBox->load()); s.place = juce::jlimit (0, 3, (int) pPlace->load());
    s.litres = juce::jlimit (4.0, 200.0, (double) pLit->load()); s.volume = juce::jlimit (0.0, 100.0, (double) pVol->load());
    s.ownBox = haveBox.load() && pOwn->load() > 0.5f;
    return s;
}

void HiFiProcessor::prepareToPlay (double fs, int block)
{
    rate = fs; block = juce::jmax (1, block);
    const int stages = fs < 60000.0 ? 2 : (fs < 120000.0 ? 1 : 0);
    over = std::make_unique<juce::dsp::Oversampling<double>> ((size_t) 2, (size_t) stages, juce::dsp::Oversampling<double>::filterHalfBandFIREquiripple, true, true);
    over->initProcessing ((size_t) block);
    latency = juce::roundToInt (over->getLatencyInSamples());
    setLatencySamples (latency);
    dry.setSize (2, block); wet.setSize (2, block); conv.setSize (2, block);
    fade.setSize (2, block * (1 << stages)); delay.setSize (2, latency + 1);
    current = settings(); design = hifi::Design::make (current, fs * (1 << stages));
    warmLen = juce::roundToInt (0.045 * fs * (1 << stages)); fadeLen = warmLen + juce::jmax (1, juce::roundToInt (0.035 * fs * (1 << stages)));
    wakeLen = juce::roundToInt (0.045 * fs); wetMix.reset (fs, 0.03); fixMix.reset (fs, 0.03);
    wetMix.setCurrentAndTargetValue (pOn->load() > 0.5f ? 1.0 : 0.0);
    fixMix.setCurrentAndTargetValue (pFix->load() > 0.5f && haveMon ? 1.0 : 0.0);
    const juce::dsp::ProcessSpec spec { fs, (juce::uint32) block, 2 };
    rebuildConvolvers(); boxConv.prepare (spec); monConv.prepare (spec);
    reset();
}

void HiFiProcessor::reset()
{
    for (auto& c : chain) c.reset();
    fadeLeft = 0; delayPos = 0; wakeLeft = 0; wasActive = wetMix.getTargetValue() > 0.0; wasFixing = false; delay.clear(); if (over != nullptr) over->reset(); boxConv.reset(); monConv.reset();
}

void HiFiProcessor::rebuildConvolvers()
{
    const juce::ScopedLock sl (curveLock); const double fs = rate;
    const auto load = [fs] (juce::dsp::Convolution& c, juce::AudioBuffer<float> ir)
    { c.loadImpulseResponse (std::move (ir), fs, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no); };
    if (boxCurve.valid()) load (boxConv, minimumPhase ([this] (double f) { return juce::jmax (-60.0, boxCurve.at (f)); }, fs));
    if (monCurve.valid()) load (monConv, minimumPhase ([this] (double f) { return monCurve.correction (f); }, fs));
}

bool HiFiProcessor::loadCurve (bool forMonitors, const juce::String& text)
{
    auto c = Curve::parse (text);
    if (! c.valid()) return false;
    { const juce::ScopedLock sl (curveLock); (forMonitors ? monCurve : boxCurve) = c; (forMonitors ? monText : boxText) = text; }
    rebuildConvolvers(); (forMonitors ? haveMon : haveBox) = true;
    return true;
}
void HiFiProcessor::clearCurve (bool forMonitors)
{
    (forMonitors ? haveMon : haveBox) = false;
    const juce::ScopedLock sl (curveLock); (forMonitors ? monCurve : boxCurve) = {}; (forMonitors ? monText : boxText) = {};
}
bool HiFiProcessor::hasCurve (bool m) const { return m ? haveMon.load() : haveBox.load(); }
double HiFiProcessor::ownBoxDb (double f) const { const juce::ScopedLock sl (curveLock); return boxCurve.valid() ? boxCurve.at (f) : 0.0; }

template <typename T>
void HiFiProcessor::run (juce::AudioBuffer<T>& buffer, bool hostBypass)
{
    juce::ScopedNoDenormals nd;
    const int total = buffer.getNumSamples(), chans = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels()), cap = dry.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, total);
    if (over == nullptr || chans == 0 || total == 0) return;
    doubleHost = std::is_same_v<T, double>;
    const bool exporting = isNonRealtime() && pExport->load() > 0.5f, off = hostBypass || exporting;
    const auto want = settings(); const bool fixOn = ! off && haveMon.load() && pFix->load() > 0.5f;
    wetMix.setTargetValue (! off && pOn->load() > 0.5f ? 1.0 : 0.0); fixMix.setTargetValue (fixOn ? 1.0 : 0.0);
    if (exporting) { wetMix.setCurrentAndTargetValue (0.0); fixMix.setCurrentAndTargetValue (0.0); }   // la exportacion sale intacta desde la primera muestra
    double aPk = 0, wPk = 0;

    for (int start = 0; start < total; start += cap)
    {
        const int n = juce::jmin (cap, total - start);
        for (int c = 0; c < 2; ++c)
        {
            const auto* s = buffer.getReadPointer (juce::jmin (c, chans - 1), start); auto* w = wet.getWritePointer (c); auto* d = dry.getWritePointer (c); auto* dl = delay.getWritePointer (c);
            int pos = delayPos; const int len = delay.getNumSamples();
            for (int i = 0; i < n; ++i)
            {
                const double x = std::isfinite ((double) s[i]) ? (double) s[i] : 0.0;
                w[i] = x; dl[pos] = x; if (++pos == len) pos = 0; d[i] = dl[pos];
            }
            if (c == 1) delayPos = pos;
        }
        juce::dsp::AudioBlock<double> block (wet.getArrayOfWritePointers(), 2, (size_t) n);
        const bool active = wetMix.isSmoothing() || wetMix.getTargetValue() > 0.0;
        if (active && ! wasActive)      // al reactivar: filtros limpios y un instante en silencio antes del cruce
        {
            over->reset(); boxConv.reset(); for (auto& c : chain) c.reset();
            current = want; design = hifi::Design::make (want, design.fs); fadeLeft = 0; wakeLeft = wakeLen;
        }
        wasActive = active;
        if (active)
        {
            if (fadeLeft == 0 && ! (want == current))
            {
                designNext = hifi::Design::make (want, design.fs); for (auto& c : chainNext) c.reset(); current = want;   // la cadena nueva se estabiliza en silencio antes del cruce
                fadeLeft = fadeLen;
            }
            auto up = over->processSamplesUp (block); const int m = (int) up.getNumSamples();
            const int fadeN = juce::jmin (fadeLeft, m);
            for (size_t c = 0; c < 2; ++c)
            {
                auto* x = up.getChannelPointer (c); int i = 0;
                for (; i < fadeN; ++i)
                {
                    const double t = juce::jmax (0.0, (double) (fadeLen - fadeLeft + i - warmLen) / (fadeLen - warmLen)), g = t * t * (3.0 - 2.0 * t), a = chain[c].process (design, x[i], aPk, wPk), b = chainNext[c].process (designNext, x[i], aPk, wPk);
                    x[i] = a + (b - a) * g;
                }
                if (fadeN > 0 && fadeN == fadeLeft) { for (; i < m; ++i) x[i] = chainNext[c].process (designNext, x[i], aPk, wPk); }
                else for (; i < m; ++i) x[i] = chain[c].process (design, x[i], aPk, wPk);
            }
            if (fadeN > 0) { fadeLeft -= fadeN; if (fadeLeft == 0) { chain = chainNext; design = designNext; } }
            over->processSamplesDown (block);
            for (size_t c = 0; c < 2; ++c) if (! std::isfinite (wet.getSample ((int) c, n - 1))) { chain[c].reset(); wet.clear ((int) c, 0, n); }
        }
        const auto convolve = [&] (juce::dsp::Convolution& cv, juce::AudioBuffer<double>& b)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) conv.setSample (c, i, (float) b.getSample (c, i));
            juce::dsp::AudioBlock<float> cb (conv.getArrayOfWritePointers(), 2, (size_t) n); cv.process (juce::dsp::ProcessContextReplacing<float> (cb));
        };
        if (active && want.ownBox)
        {
            convolve (boxConv, wet);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) wet.setSample (c, i, conv.getSample (c, i));
        }
        for (int i = 0; i < n; ++i)
        {
            double g = 0.0; if (wakeLeft > 0) --wakeLeft; else g = wetMix.getNextValue();
            for (int c = 0; c < 2; ++c) wet.setSample (c, i, g <= 0.0 ? dry.getSample (c, i) : dry.getSample (c, i) + (wet.getSample (c, i) - dry.getSample (c, i)) * g);
        }
        // lo que se ve es el sonido de la caja, sin la correccion de los monitores
        int rp = ringPos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            ringIn[(size_t) rp] = (float) (0.5 * (dry.getSample (0, i) + dry.getSample (1, i))); ringOut[(size_t) rp] = (float) (0.5 * (wet.getSample (0, i) + wet.getSample (1, i)));
            rp = (rp + 1) & (ringSize - 1);
        }
        ringPos.store (rp, std::memory_order_release);
        const bool fixing = fixMix.isSmoothing() || fixMix.getTargetValue() > 0.0;
        if (fixing && ! wasFixing) monConv.reset();
        wasFixing = fixing;
        if (fixing)
        {
            convolve (monConv, wet);
            for (int i = 0; i < n; ++i) { const double g = fixMix.getNextValue(); for (int c = 0; c < 2; ++c) wet.setSample (c, i, wet.getSample (c, i) + (conv.getSample (c, i) - wet.getSample (c, i)) * g); }
        }
        for (int c = 0; c < chans; ++c) { auto* o = buffer.getWritePointer (c, start); const auto* w = wet.getReadPointer (c); for (int i = 0; i < n; ++i) o[i] = (T) w[i]; }
    }
    const auto hold = [&] (std::atomic<float>& a, double v) { const float decay = (float) std::exp (-total / (0.6 * getSampleRate())); a = juce::jmax ((float) v, a.load() * decay); };
    hold (ampPeak, aPk); hold (wooferPeak, wPk);
}

void HiFiProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto t = apvts.copyState();
    { const juce::ScopedLock sl (curveLock); t.setProperty ("miCaja", boxText, nullptr); t.setProperty ("misMonitores", monText, nullptr); }
    t.setProperty ("ancho", editorW.get(), nullptr);
    if (auto x = t.createXml()) copyXmlToBinary (*x, out);
}
void HiFiProcessor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size);
    if (x == nullptr || ! x->hasTagName (apvts.state.getType())) return;
    auto t = juce::ValueTree::fromXml (*x);
    for (bool m : { false, true }) { const auto s = t.getProperty (m ? "misMonitores" : "miCaja").toString(); if (s.isEmpty() || ! loadCurve (m, s)) clearCurve (m); }
    editorW = juce::jlimit (720, 2400, (int) t.getProperty ("ancho", 1200));
    t.removeProperty ("miCaja", nullptr); t.removeProperty ("misMonitores", nullptr);
    apvts.replaceState (t);
}

juce::AudioProcessorEditor* HiFiProcessor::createEditor() { return new HiFiEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HiFiProcessor(); }
