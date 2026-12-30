#include "AudioPage.h"

using juce::Colour;
namespace
{
const Colour ground (0xff1a1d21), deep (0xff111316), card (0xff24282d), raised (0xff3a4047), white (0xffffffff), ink (0xffe9ecef), soft (0xffa7b0b9), softer (0xffb4bcc4), line (0xff434a52), blue (0xff3fa9ff), blueText (0xff8fcbff), red (0xffff7a6b), amber (0xffffc24d);
juce::String db (float v) { return v < 1.0e-5f ? es ("sin señal") : juce::String (juce::Decibels::gainToDecibels (v), 1) + " dB"; }
float unit (float v) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (v, -72.0f) + 72.0f) / 72.0f); }
void bar (juce::Graphics& g, juce::Rectangle<float> r, float v) { g.setColour (Colour (0xff343a41)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); const float w = r.getWidth() * unit (v); if (w > 1) { g.setColour (v > 0.985f ? red : blue); g.fillRoundedRectangle (r.withWidth (juce::jmax (r.getHeight(), w)), r.getHeight() * 0.5f); } }
}

AppLook::AppLook()
{
    setColour (juce::ComboBox::textColourId, ink); setColour (juce::ComboBox::backgroundColourId, ground); setColour (juce::ComboBox::outlineColourId, line); setColour (juce::ComboBox::arrowColourId, softer);
    setColour (juce::ScrollBar::thumbColourId, Colour (0xff59616a)); setColour (juce::ResizableWindow::backgroundColourId, ground);
}
void AppLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (0.5f); g.setColour (ground); g.fillRoundedRectangle (r, 8); g.setColour (b.hasKeyboardFocus (true) ? white : line); g.drawRoundedRectangle (r, 8, 1);
    juce::Path p; const float x = (float) w - 20, y = (float) h * 0.5f; p.startNewSubPath (x - 5, y - 2.5f); p.lineTo (x, y + 2.5f); p.lineTo (x + 5, y - 2.5f); g.setColour (b.isEnabled() ? softer : line); g.strokePath (p, juce::PathStrokeType (1.8f));
}

//==============================================================================
int AudioPage::Channels::rows() const { auto* d = page.e.devices.getCurrentAudioDevice(); const int n = d == nullptr ? page.e.simulatedInputs : juce::jmin (AppEngine::maxChannels, d->getActiveInputChannels().countNumberOfSetBits()); return page.e.stereo ? (n + 1) / 2 : n; }
juce::String AudioPage::Channels::name (int r) const
{
    if (page.e.stereo) return "Entradas " + juce::String (2 * r + 1) + " y " + juce::String (2 * r + 2);
    auto* d = page.e.devices.getCurrentAudioDevice(); const auto names = d != nullptr ? d->getInputChannelNames() : juce::StringArray(); const auto n = names[r].trim(); return n.isNotEmpty() ? n : "Entrada " + juce::String (r + 1);
}
void AudioPage::Channels::paint (juce::Graphics& g)
{
    const int first = page.e.channel; const bool st = page.e.stereo;
    for (int r = 0; r < rows(); ++r)
    {
        auto a = juce::Rectangle<int> (0, r * 38, getWidth(), 36); if (! g.getClipBounds().intersects (a)) continue; const bool on = (st ? first / 2 : first) == r;
        if (on) { g.setColour (Colour (0xff1c3042)); g.fillRoundedRectangle (a.toFloat(), 7); }
        const int c = st ? 2 * r : r; const float v = st ? juce::jmax (page.e.inPeak[(size_t) c].load(), c + 1 < AppEngine::maxChannels ? page.e.inPeak[(size_t) c + 1].load() : 0.0f) : page.e.inPeak[(size_t) c].load();
        g.setColour (on ? white : ink); g.setFont (page.look.font (13, on ? 600 : 500)); g.drawText (name (r), a.reduced (10, 0).removeFromLeft (130), juce::Justification::centredLeft);
        bar (g, juce::Rectangle<float> (146, (float) a.getCentreY() - 3, (float) getWidth() - 232, 6), v); g.setColour (softer); g.setFont (page.look.font (12)); g.drawText (db (v), a.reduced (10, 0).removeFromRight (70), juce::Justification::centredRight);
    }
}
void AudioPage::Channels::mouseDown (const juce::MouseEvent& m) { const int r = m.y / 38; if (r >= 0 && r < rows()) { page.e.channel = page.e.stereo ? 2 * r : r; repaint(); } }

//==============================================================================
AudioPage::AudioPage (AppEngine& engine, AppLook& l, std::function<void()> goHome) : e (engine), look (l),
      home (l, FlatButton::Kind::segment, "Equipo"), here (l, FlatButton::Kind::segment, "Audio"), stereo (l, FlatButton::Kind::segment, es ("Estéreo")), mono (l, FlatButton::Kind::segment, "Mono"),
      monitor (l, FlatButton::Kind::toggle, "Escuchar la entrada"), panel (l, FlatButton::Kind::toggle, "Panel del driver"), fixLatency (l, FlatButton::Kind::primary, "Corregir latencia"),
      mic (l, FlatButton::Kind::toggle, es ("Medir con micrófono")), soundSettings (l, FlatButton::Kind::toggle, "Abrir sonido de Windows")
{
    const char* t[][2] = { { "Entradas de la placa", "Analiza lo que entra por tu interfaz" }, { "Analizar Windows", "Muestra lo que suena, sin cambiarlo" }, { "Escuchar por el equipo", "Pasa el sonido de Windows por las cajas" } };
    for (int i = 0; i < 3; ++i) { auto* b = modes.add (new FlatButton (look, FlatButton::Kind::option, es (t[i][0]), es (t[i][1]))); addAndMakeVisible (b); b->setBounds (44, 112 + i * 72, 328, 64); b->setEnabled (i == 0 || Loopback::supported()); b->onClick = [this, i] { e.setMode (i); fill(); }; }
    for (auto* b : { &home, &here, &stereo, &mono, &monitor, &panel, &fixLatency, &mic, &soundSettings }) addAndMakeVisible (b);
    home.setBounds (176, 18, 78, 28); here.setBounds (254, 18, 78, 28); here.setOn (true); home.onClick = std::move (goHome);
    stereo.setBounds (620, 82, 80, 26); mono.setBounds (700, 82, 72, 26); stereo.onClick = [this] { e.channel = e.channel / 2 * 2; e.stereo = true; fill(); }; mono.onClick = [this] { e.stereo = false; fill(); };
    monitor.setBounds (828, 236, 328, 36); panel.setBounds (828, 282, 328, 36); soundSettings.setBounds (828, 282, 328, 36); fixLatency.setBounds (626, 672, 334, 44); mic.setBounds (972, 672, 178, 44);
    monitor.setTooltip (es ("Bajá el volumen antes: con un micrófono abierto puede acoplar")); monitor.onClick = [this] { e.monitor = ! e.monitor; };
    panel.onClick = [this] { if (auto* d = e.devices.getCurrentAudioDevice()) if (d->hasControlPanel() && d->showControlPanel()) e.devices.restartLastAudioDevice(); };
    soundSettings.onClick = [] { juce::URL ("ms-settings:sound").launchInDefaultBrowser(); }; fixLatency.onClick = [this] { startLatency(); }; mic.onClick = [this] { micMenu(); };
    int y = 424; for (auto* c : { &type, &output, &input, &rate, &buffer }) { addAndMakeVisible (c); c->setLookAndFeel (&look); c->setBounds (150, y, 424, 36); y += 46; } rate.setBounds (150, 562, 424, 36); buffer.setBounds (150, 608, 424, 36);
    addAndMakeVisible (windowsOut); windowsOut.setLookAndFeel (&look); windowsOut.setBounds (420, 268, 360, 36);
    type.setTitle ("Sistema de audio"); output.setTitle ("Salida"); input.setTitle ("Entrada"); rate.setTitle ("Muestreo"); buffer.setTitle ("Buffer"); windowsOut.setTitle ("Salida de Windows");
    type.onChange = [this] { if (! filling) { e.devices.setCurrentAudioDeviceType (type.getText(), true); fill(); } };
    output.onChange = [this] { if (! filling) change ([this] (auto& s) { s.outputDeviceName = output.getSelectedId() == 1 ? juce::String() : output.getText(); if (auto* t2 = e.devices.getCurrentDeviceTypeObject()) if (! t2->hasSeparateInputsAndOutputs()) s.inputDeviceName = s.outputDeviceName; s.sampleRate = 0; s.bufferSize = 0; }); };
    input.onChange = [this] { if (! filling) change ([this] (auto& s) { s.inputDeviceName = input.getSelectedId() == 1 ? juce::String() : input.getText(); }); };
    rate.onChange = [this] { if (! filling) change ([this] (auto& s) { s.sampleRate = rate.getSelectedId(); }); }; buffer.onChange = [this] { if (! filling) change ([this] (auto& s) { s.bufferSize = buffer.getSelectedId(); }); };
    windowsOut.onChange = [this] { if (! filling) { const int i = windowsOut.getSelectedId() - 2; e.setSource (i >= 0 && i < (int) outs.size() ? juce::String::fromUTF8 (outs[(size_t) i].id.c_str()) : juce::String()); } };
    view.setViewedComponent (&channels, false); view.setScrollBarsShown (true, false); view.setScrollBarThickness (8); addAndMakeVisible (view); view.setBounds (412, 176, 376, 150);
    setSize (Panel::W, Panel::H); e.devices.addChangeListener (this); fillOutputs(); fill(); startTimerHz (24);
}
AudioPage::~AudioPage() { e.devices.removeChangeListener (this); for (auto* c : { &type, &output, &input, &rate, &buffer, &windowsOut }) c->setLookAndFeel (nullptr); }

void AudioPage::change (std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)> f)
{
    auto s = e.devices.getAudioDeviceSetup(); f (s); s.useDefaultInputChannels = s.useDefaultOutputChannels = true; const auto err = e.devices.setAudioDeviceSetup (s, true);
    if (err.isNotEmpty()) e.audioDeviceError (err); measuredMs = -1; latencyText = {}; fill();
}

void AudioPage::fillOutputs()
{
    outs = Loopback::outputs(); const juce::ScopedValueSetter<bool> guard (filling, true); defaultOut = {}; windowsOut.clear (juce::dontSendNotification); int sel = 1;
    for (size_t i = 0; i < outs.size(); ++i) { const auto n = juce::String::fromUTF8 (outs[i].name.c_str()); if (outs[i].isDefault) defaultOut = n; windowsOut.addItem (n, (int) i + 2); if (e.source == juce::String::fromUTF8 (outs[i].id.c_str())) sel = (int) i + 2; }
    windowsOut.addItem (es ("Predeterminada de Windows"), 1); windowsOut.setSelectedId (sel, juce::dontSendNotification);
}

void AudioPage::fill()
{
    const juce::ScopedValueSetter<bool> guard (filling, true); auto* t = e.devices.getCurrentDeviceTypeObject(); auto* d = e.devices.getCurrentAudioDevice(); const auto s = e.devices.getAudioDeviceSetup();
    type.clear (juce::dontSendNotification); int i = 1; for (auto* q : e.devices.getAvailableDeviceTypes()) type.addItem (q->getTypeName(), i++); type.setText (e.devices.getCurrentAudioDeviceType(), juce::dontSendNotification);
    const bool sep = t != nullptr && t->hasSeparateInputsAndOutputs();
    const auto list = [&] (juce::ComboBox& c, bool in, const juce::String& cur) { c.clear (juce::dontSendNotification); c.addItem (in ? "Ninguna" : "Ninguna", 1); if (t != nullptr) { int k = 2; for (auto& n : t->getDeviceNames (in)) c.addItem (n, k++); } if (cur.isEmpty()) c.setSelectedId (1, juce::dontSendNotification); else c.setText (cur, juce::dontSendNotification); };
    list (output, false, s.outputDeviceName); list (input, true, s.inputDeviceName); input.setEnabled (sep); if (! sep) input.setText (es ("La misma placa"), juce::dontSendNotification);
    rate.clear (juce::dontSendNotification); buffer.clear (juce::dontSendNotification); rate.setEnabled (d != nullptr); buffer.setEnabled (d != nullptr);
    if (d != nullptr)
    {
        for (auto r : d->getAvailableSampleRates()) if (r >= 44100) rate.addItem (juce::String (r / 1000.0, std::fmod (r, 1000.0) > 0.5 ? 1 : 0) + " kHz", juce::roundToInt (r)); rate.setSelectedId (juce::roundToInt (d->getCurrentSampleRate()), juce::dontSendNotification);
        const int cur = d->getCurrentBufferSizeSamples(); bool has = false; const auto item = [&] (int b) { buffer.addItem (juce::String (b) + " muestras (" + juce::String (1000.0 * b / d->getCurrentSampleRate(), 1) + " ms)", b); has |= b == cur; }; for (int b : d->getAvailableBufferSizes()) if (b >= 16) item (b); if (! has && cur > 0) item (cur); buffer.setSelectedId (cur, juce::dontSendNotification);
    }
    const int m = e.mode(); for (int k = 0; k < 3; ++k) modes[k]->setOn (k == m); const bool in = m == AppEngine::inputs;
    stereo.setVisible (in); mono.setVisible (in); view.setVisible (in); monitor.setVisible (in); windowsOut.setVisible (! in); soundSettings.setVisible (! in && Loopback::supported()); panel.setVisible (in && d != nullptr && d->hasControlPanel()); stereo.setOn (e.stereo); mono.setOn (! e.stereo);
    const int n = channels.rows(); if (e.channel >= (e.stereo ? 2 * n : n)) e.channel = 0; channels.setSize (368, juce::jmax (1, n * 38)); repaint();
}

juce::String AudioPage::windowsWarning() const
{
    if (! e.capture.running())
        return es ("No pude capturar esa salida. Probá con otra.");
    if (e.mode() == AppEngine::analyse)
        return es ("Listo. Los programas que usan la placa en modo exclusivo no aparecen acá.");
    juce::String src = windowsOut.getSelectedId() == 1 ? defaultOut : windowsOut.getText(); auto* d = e.devices.getCurrentAudioDevice(); if (d == nullptr) return es ("Elegí una salida de audio abajo.");
    const auto dev = d->getName(); const bool cable = src.containsIgnoreCase ("cable") || src.containsIgnoreCase ("virtual");
    if (! cable && (src.containsIgnoreCase (dev) || dev.containsIgnoreCase (src))) return es ("Vas a oír el sonido doble: Windows tiene que salir por un cable virtual u otra salida.");
    return cable ? es ("Listo. Windows sale por el cable y vos lo escuchás por ") + dev + "." : es ("Si oís el sonido doble, mandá Windows a un cable virtual.");
}

//==============================================================================
void AudioPage::startLatency()
{
    auto* d = e.devices.getCurrentAudioDevice(); if (d == nullptr) { latencyText = es ("Primero elegí una salida de audio."); repaint(); return; }
    if (job != Job::none) return;
    tryList.clear(); for (int b : d->getAvailableBufferSizes()) if (b >= 64 && b <= 1024) tryList.addIfNotAlreadyThere (b); tryList.sort(); if (tryList.isEmpty()) tryList.add (d->getCurrentBufferSizeSamples());
    tryIndex = -1; measuredMs = -1; job = Job::settle; due = 0; latencyStep();
}
void AudioPage::latencyStep()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (now < due) return;
    auto* d = e.devices.getCurrentAudioDevice(); if (d == nullptr) { job = Job::none; latencyText = es ("La placa se desconectó."); fill(); return; }
    const auto ping = [&] { job = Job::ping; latencyText = es ("Midiendo la demora real..."); auto s = measure::sweep (d->getCurrentSampleRate(), 300, 9000, 0.25, 0.25f); s.insert (s.begin(), (size_t) (d->getCurrentSampleRate() * 0.05), 0.0f); e.play (std::move (s), 0.6); };
    if (job == Job::settle)
    {
        if (++tryIndex >= tryList.size()) { ping(); return; }
        const int b = tryList[tryIndex]; latencyText = "Probando buffer de " + juce::String (b) + " muestras...";
        if (d->getCurrentBufferSizeSamples() != b) { auto s = e.devices.getAudioDeviceSetup(); s.bufferSize = b; e.devices.setAudioDeviceSetup (s, true); }
        job = Job::watch; warmed = false; due = juce::Time::getMillisecondCounter() + 700; fill(); return;
    }
    if (job == Job::watch)
    {
        // el primer tramo se descarta: algunos drivers tardan en estabilizarse al cambiar de buffer
        if (! warmed) { warmed = true; e.resetGlitches(); due = now + 2000; return; }
        warmed = false;
        if (e.glitches == 0 && e.load < 0.6f) ping(); else { job = Job::settle; due = 0; }
        return;
    }
    if (job == Job::ping && ! e.busy())
    {
        job = Job::none; const double fs = d->getCurrentSampleRate(); const int real = measure::delay (e.sent, e.got), said = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples(), b = d->getCurrentBufferSizeSamples();
        if (real >= 0) { measuredMs = 1000.0 * real / fs; const int diff = real - said; latencyText = "Buffer en " + juce::String (b) + ". Demora real: " + juce::String (real) + " muestras. " + (std::abs (diff) <= 2 ? es ("El driver la informa bien, no hay nada que compensar.") : es ("El driver informa ") + juce::String (said) + es (". Para grabar en tu DAW, compensá ") + juce::String (diff) + " muestras."); }
        else latencyText = "Buffer en " + juce::String (b) + es (", el menor estable. Para medir la demora real, conectá una salida de la placa a la entrada elegida y repetí.");
        fill();
    }
}

void AudioPage::micMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&look); m.addSectionHeader (es ("Suena un barrido de 5 segundos. Empezá con el volumen bajo.")); m.addItem (1, es ("Medir mis monitores, para corregirlos")); m.addItem (2, es ("Medir una caja, para emularla"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&mic), [safe = juce::Component::SafePointer<AudioPage> (this)] (int r)
    {
        if (safe == nullptr || r == 0 || safe->job != Job::none) return;
        auto& s = *safe; auto* d = s.e.devices.getCurrentAudioDevice(); if (d == nullptr || s.channels.rows() == 0) { s.latencyText = es ("Elegí una entrada con el micrófono conectado."); s.repaint(); return; }
        s.micForMonitors = r == 1; s.job = Job::mic; s.latencyText = es ("Midiendo, hacé silencio..."); auto w = measure::sweep (d->getCurrentSampleRate(), 20, juce::jmin (20000.0, d->getCurrentSampleRate() * 0.45), 5.0, 0.35f); s.e.play (std::move (w), 1.5); s.repaint();
    });
}
void AudioPage::finishMic()
{
    job = Job::none; auto* d = e.devices.getCurrentAudioDevice();
    if (d == nullptr) return;
    const auto r = measure::response (e.sent, e.got, d->getCurrentSampleRate());
    if (r.error == "satura") latencyText = es ("El micrófono saturó. Bajá la ganancia y repetí."); else if (r.error.isNotEmpty() || ! e.proc.loadCurve (micForMonitors, r.text)) latencyText = es ("La señal llegó muy débil. Revisá la entrada elegida y subí el volumen.");
    else { if (auto* q = e.proc.apvts.getParameter (micForMonitors ? "fix" : "own")) q->setValueNotifyingHost (1.0f); latencyText = micForMonitors ? es ("Listo: tus monitores quedaron corregidos.") : es ("Listo: la caja medida ya está en uso. La encontrás en Mi caja."); }
    repaint();
}

void AudioPage::timerCallback()
{
    if (job == Job::mic) { if (! e.busy()) finishMic(); } else if (job != Job::none) latencyStep();
    if (++ticks % 72 == 0 && isShowing() && ! windowsOut.isPopupActive()) fillOutputs();
    if (isShowing()) { monitor.setOn (e.monitor); fixLatency.setEnabled (job == Job::none); mic.setEnabled (job == Job::none); const int n = channels.rows(); if (n != lastWidthRows) { lastWidthRows = n; fill(); } repaint(); }
}

void AudioPage::paint (juce::Graphics& g)
{
    const auto left = juce::Justification::centredLeft, right = juce::Justification::centredRight, top = juce::Justification::topLeft; g.fillAll (ground); auto* d = e.devices.getCurrentAudioDevice(); const double fs = d != nullptr ? d->getCurrentSampleRate() : 48000; const int m = e.mode();
    const auto say = [&] (const juce::String& t, juce::Rectangle<int> r, float px, int w, Colour c, juce::Justification j) { g.setColour (c); g.setFont (look.font (px, w)); g.drawText (t, r, j); };
    const auto wrap = [&] (const juce::String& t, juce::Rectangle<int> r, float px, Colour c) { g.setColour (c); g.setFont (look.font (px)); g.drawFittedText (t, r, top, juce::jmax (1, r.getHeight() / juce::roundToInt (px * 1.35f)), 1.0f); };
    g.setColour (white); g.setFont (look.brand (13.0f)); g.drawText ("HiFi Cabinets", 28, 14, 146, 36, left); g.setColour (deep); g.fillRoundedRectangle (173, 15, 162, 34, 8);
    say (d == nullptr ? es ("Sin dispositivo de audio") : juce::String (fs / 1000.0, std::fmod (fs, 1000.0) > 0.5 ? 1 : 0) + " kHz   " + juce::String (d->getCurrentBitDepth()) + " bits   buffer " + juce::String (d->getCurrentBufferSizeSamples()), { 700, 14, 472, 36 }, 13, 600, d == nullptr ? red : white, right);
    g.setColour (card); g.fillRoundedRectangle (28, 70, 360, 268, 12); g.fillRoundedRectangle (404, 70, 392, 268, 12); g.fillRoundedRectangle (812, 70, 360, 268, 12); g.setColour (deep); g.fillRoundedRectangle (28, 362, 562, 370, 12); g.fillRoundedRectangle (610, 362, 562, 370, 12);
    say (es ("Qué analizar"), { 46, 82, 300, 24 }, 16, 600, white, left); say (es ("Señal"), { 420, 82, 150, 24 }, 16, 600, white, left);
    for (int c = 0; c < 2; ++c) { const int y = 118 + c * 26; say (c == 0 ? "L" : "R", { 420, y, 20, 20 }, 13, 600, ink, left); bar (g, { 442, (float) y + 7, 170, 6 }, e.peak[c]); say (db (e.peak[c]), { 616, y, 74, 20 }, 12.5f, 600, e.peak[c] > 0.985f ? red : white, right); say ("RMS " + juce::String (juce::Decibels::gainToDecibels (std::sqrt (e.rms[c].load()), -99.0f), 1), { 694, y, 88, 20 }, 12, 400, softer, right); }
    if (m != AppEngine::inputs)
    {
        const char* rows[] = { "Tiendas digitales", "Navegador" }; for (int i = 0; i < 2; ++i) { const int y = 176 + i * 30; g.setColour (line); g.fillRect (420, y, 360, 1); say (es (rows[i]), { 420, y, 200, 30 }, 13.5f, 500, ink, left); say (m == AppEngine::listen ? "Por el equipo" : "Se analiza", { 600, y, 180, 30 }, 13, 500, blueText, right); }
        say (es ("Salida de Windows que se captura"), { 420, 244, 360, 20 }, 12.5f, 400, softer, left); wrap (windowsWarning(), { 420, 309, 360, 26 }, 12, e.capture.running() ? softer : amber);
    }
    else if (channels.rows() == 0) wrap (es ("Esta placa no tiene entradas activas. Elegí otra en Entrada, abajo."), { 420, 186, 360, 60 }, 14, amber);
    say ("Tu interfaz", { 828, 82, 300, 24 }, 16, 600, white, left); g.setColour (white); g.setFont (look.font (20, 600)); g.drawFittedText (d != nullptr ? d->getName() : es ("Ninguna"), 828, 118, 328, 54, top, 2, 0.8f);
    { const juce::ScopedLock sl (e.errorLock); wrap (e.error.isNotEmpty() ? e.error : (d != nullptr ? d->getTypeName() + ", " + juce::String (d->getActiveInputChannels().countNumberOfSetBits()) + " entradas y " + juce::String (d->getActiveOutputChannels().countNumberOfSetBits()) + " salidas en uso" : juce::String()), { 828, 178, 328, 40 }, 13, e.error.isNotEmpty() ? amber : softer); }
    say ("Motor de audio", { 50, 378, 300, 26 }, 16, 600, white, left); const char* names[] = { "Sistema", "Salida", "Entrada", "Muestreo", "Buffer" }; for (int i = 0; i < 5; ++i) say (es (names[i]), { 50, 424 + i * 46, 96, 36 }, 14, 400, ink, left);
    const auto ty = e.devices.getCurrentAudioDeviceType(); wrap (ty == "ASIO" ? es ("Directo a la placa, sin el mezclador de Windows. Es la opción con menos latencia.") : ty.contains ("Exclusive") ? es ("Toma la placa entera: nada más suena mientras la app está abierta.") : es ("Convive con los otros programas, con más latencia. Para medir tu interfaz, probá ASIO."), { 50, 668, 520, 44 }, 13.5f, Colour (0xffc3cad1));
    const double a = d != nullptr ? 1000.0 * d->getInputLatencyInSamples() / fs : 0, b = d != nullptr ? 1000.0 * d->getOutputLatencyInSamples() / fs : 0, p = 1000.0 * e.proc.getLatencySamples() / fs; say ("Latencia", { 632, 378, 200, 26 }, 16, 600, white, left); say (juce::String (measuredMs >= 0 ? measuredMs + p : a + b + p, 1) + " ms", { 900, 374, 250, 40 }, 32, 600, white, right);
    const std::pair<const char*, double> lat[] = { { "Entrada", a }, { "Proceso", p }, { "Salida", b } }; for (int i = 0; i < 3; ++i) { const int y = 434 + i * 32; say (lat[i].first, { 632, y, 80, 22 }, 14, 400, ink, left); g.setColour (Colour (0xff2a2f35)); g.fillRoundedRectangle (722, (float) y + 5, 340, 12, 6); g.setColour (blue); g.fillRoundedRectangle (722, (float) y + 5, lat[i].second < 0.05 ? 0.0f : juce::jlimit (12.0f, 340.0f, (float) lat[i].second * 340.0f / 30.0f), 12, 6); say (juce::String (lat[i].second, 1) + " ms", { 1070, y, 80, 22 }, 14, 600, white, right); }
    wrap (latencyText.isNotEmpty() ? latencyText : es ("Conectá una salida de la placa a la entrada elegida, con un cable. El botón busca el menor buffer estable y mide la demora real. La señal de prueba suena fuerte: bajá los monitores."), { 632, 540, 518, 90 }, 14, Colour (0xffc3cad1));
    if (e.busy()) { const float t = (float) (juce::Time::getMillisecondCounter() % 1400) / 1400.0f; g.setColour (blue); g.fillRoundedRectangle (632 + 400 * t, 644, 118, 4, 2); }
    look.drawBrand (g, 28, 742); juce::ignoreUnused (soft);
}
