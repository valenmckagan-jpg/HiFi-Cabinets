#include "PluginEditor.h"
#include "BinaryData.h"
#include <tuple>
#include <utility>

using juce::Colour;
juce::String es (const char* utf8) { return juce::String (juce::CharPointer_UTF8 (utf8)); }

namespace
{
const Colour ground (0xff1a1d21), deep (0xff111316), card (0xff24282d), raised (0xff3a4047), white (0xffffffff), ink (0xffe9ecef),
             soft (0xffa7b0b9), softer (0xffb4bcc4), line (0xff434a52), blue (0xff3fa9ff), blueText (0xff8fcbff), blueFill (0xff1c3042), blueLine (0xff2f6fa3), well (0xff59616a);

struct Item { const char *name, *detail; };
const Item ampItems[] = { { "Válvulas single ended", "H2 suave, graves sueltos" }, { "Válvulas push-pull", "H3 cálido, más potencia" }, { "Transistor", "Firme y neutro" }, { "Clase A", "Limpio, H2 muy bajo" }, { "Híbrido", "Previo a válvulas" }, { "Clase D", "Mucha potencia" } };
const Item tweeterItems[] = { { "Domo de seda", "Suave y parejo" }, { "Domo metálico", "Brillante, con pico arriba" }, { "Cinta", "Rápido y aireado" }, { "Bocina", "Frontal y con pegada" } };
const Item midItems[] = { { "Sin medio", "Dos vías" }, { "Cono de 3\"", "Presencia en 1.8 kHz" }, { "Cono de 5\"", "Voces con cuerpo" }, { "Domo medio", "Muy detallado" } };
const Item wooferItems[] = { { "5\"", "Rápido, pocos graves" }, { "6.5\"", "Equilibrado" }, { "8\"", "Graves con cuerpo" }, { "10\"", "Graves profundos" }, { "12\"", "Profundo y con aire" }, { "15\"", "Máxima pegada" } };
const Item boxItems[] = { { "Sellada", "Graves secos y controlados" }, { "Bass reflex", "Más graves por el tubo" }, { "Línea de transmisión", "Laberinto interno" }, { "Abierta", "Sin caja, graves livianos" } };
struct Model { const char *name, *detail; int tw, md, wf, bx, lit, amp; };
const Model modelItems[] = { { "Compacto", "Con clase D", 0, 0, 0, 1, 8, 5 }, { "Monitor de cinta", "Con clase A", 2, 0, 2, 1, 38, 3 }, { "Torre", "Con híbrido", 2, 2, 3, 2, 70, 4 },
                             { "Tres vías", "Con transistor", 1, 3, 4, 0, 105, 2 }, { "Gran bocina", "Con válvulas single ended", 3, 2, 5, 1, 170, 0 }, { "Panel abierto", "Con válvulas push-pull", 0, 0, 4, 3, 105, 1 } };
struct Category { const char *title, *param; const Item* items; int count; };
const Category categories[] = { { "Amplificador", "amp", ampItems, 6 }, { "Tweeter", "tweeter", tweeterItems, 4 }, { "Medio", "mid", midItems, 4 }, { "Woofer", "woofer", wooferItems, 6 }, { "Caja de resonancia", "box", boxItems, 4 } };

int modelOf (const hifi::Settings& s)
{
    for (int i = 0; i < 6; ++i) { const auto& m = modelItems[i]; if (m.tw == s.tweeter && m.md == s.mid && m.wf == s.woofer && m.bx == s.box && m.lit == juce::roundToInt (s.litres) && m.amp == s.amp) return i; }
    return -1;
}
constexpr float gx = 320, gw = 586, gy = 108, gh = 240, top = 12, span = 72;
float xOf (double f) { return gx + (float) (std::log10 (f / 20.0) / 3.0) * gw; }
float yOf (float d) { return gy + (top - juce::jlimit (top - span, top, d)) / span * gh; }
}

//==============================================================================
Look::Look()
{
    const auto f = [] (const void* d, int n) { return juce::Typeface::createSystemTypefaceFor (d, (size_t) n); };
    regular = f (BinaryData::GeistRegular_ttf, BinaryData::GeistRegular_ttfSize); medium = f (BinaryData::GeistMedium_ttf, BinaryData::GeistMedium_ttfSize); semi = f (BinaryData::GeistSemiBold_ttf, BinaryData::GeistSemiBold_ttfSize);
    michroma = f (BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
    setColour (juce::PopupMenu::backgroundColourId, card); setColour (juce::PopupMenu::textColourId, ink); setColour (juce::PopupMenu::highlightedBackgroundColourId, raised); setColour (juce::PopupMenu::highlightedTextColourId, white);
    setColour (juce::TooltipWindow::backgroundColourId, card); setColour (juce::TooltipWindow::textColourId, ink); setColour (juce::TooltipWindow::outlineColourId, line);
    setColour (juce::Label::textColourId, white); setColour (juce::Label::textWhenEditingColourId, white); setColour (juce::Label::backgroundWhenEditingColourId, deep); setColour (juce::Label::outlineWhenEditingColourId, blue);
    setColour (juce::TextEditor::highlightColourId, blueLine); setColour (juce::TextEditor::highlightedTextColourId, white); setColour (juce::CaretComponent::caretColourId, white);
}
juce::Font Look::font (float px, int w) const { return juce::Font (juce::FontOptions (w >= 600 ? semi : (w >= 500 ? medium : regular)).withPointHeight (px)); }

void Look::drawBrand (juce::Graphics& g, float x, float y) const
{
    const auto big = brand (16.5f); const float w = juce::GlyphArrangement::getStringWidth (big, "Nostalgic");
    g.setColour (ink); g.setFont (big); g.drawText ("Nostalgic", juce::Rectangle<float> (x, y, w + 6, 20), juce::Justification::centredLeft);
    g.setColour (softer); g.setFont (brand (6.5f).withExtraKerningFactor (0.32f)); g.drawText ("PLUGINS", juce::Rectangle<float> (x, y + 19, w + 4, 10), juce::Justification::centred);
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cy = (float) y + (float) h * 0.5f, l = (float) x, r = (float) (x + w);
    g.setColour (Colour (0xff434a52)); g.fillRoundedRectangle (l, cy - 3, r - l, 6, 3);
    g.setColour (blue); g.fillRoundedRectangle (l, cy - 3, pos - l, 6, 3); g.fillEllipse (pos - 9, cy - 9, 18, 18);
    if (s.hasKeyboardFocus (true)) { g.setColour (white); g.drawEllipse (pos - 11, cy - 11, 22, 22, 2); }
}

//==============================================================================
FlatButton::FlatButton (Look& l, Kind k, const juce::String& t, const juce::String& d) : juce::Button (t), look (l), kind (k), head (t), sub (d)
{
    setTitle (t + (d.isEmpty() ? "" : ", " + d)); setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void FlatButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto b = getLocalBounds().toFloat(); const auto c = juce::Justification::centred, left = juce::Justification::centredLeft;
    if (kind == Kind::segment)
    {
        if (on || over) { g.setColour (on ? raised : raised.withAlpha (0.4f)); g.fillRoundedRectangle (b, 6); }
        g.setColour (on ? white : softer); g.setFont (look.font (13, 500)); g.drawText (head, b, c);
    }
    else if (kind == Kind::toggle)
    {
        b = b.reduced (0.5f); if (on || over) { g.setColour (on ? blueFill : raised.withAlpha (0.5f)); g.fillRoundedRectangle (b, 8); }
        g.setColour (on ? blueLine : line); g.drawRoundedRectangle (b, 8, 1); g.setColour (on ? blueText : ink); g.setFont (look.font (13, 500)); g.drawText (head, b, c);
    }
    else if (kind == Kind::tab)
    {
        if (on || over) { g.setColour (on ? raised : raised.withAlpha (0.4f)); g.fillRoundedRectangle (b, 7); }
        auto r = b.reduced (14, 6); g.setColour (on ? Colour (0xffd5dbe0) : soft); g.setFont (look.font (12)); g.drawText (head, r.removeFromTop (16), left);
        g.setColour (on ? white : Colour (0xffd5dbe0)); g.setFont (look.font (14, 600)); g.drawText (sub, r, left);
    }
    else if (kind == Kind::option)
    {
        b = b.reduced (1); g.setColour (on ? blueFill : (over ? raised.withAlpha (0.6f) : deep)); g.fillRoundedRectangle (b, 8); g.setColour (on ? blue : line); g.drawRoundedRectangle (b, 8, on ? 2.0f : 1.0f);
        auto r = b.reduced (14, 8); g.setColour (white); g.setFont (look.font (15, 600)); g.drawText (head, r.removeFromTop (r.getHeight() * 0.5f), left); g.setColour (softer); g.setFont (look.font (12.5f)); g.drawText (sub, r, left);
    }
    else if (kind == Kind::primary)
    {
        g.setColour (isEnabled() ? (over ? blue.brighter (0.15f) : blue) : raised); g.fillRoundedRectangle (b, 10); g.setColour (isEnabled() ? Colour (0xff06121d) : softer); g.setFont (look.font (15, 600)); g.drawText (head, b, c);
    }
    else
    {
        juce::Path clip; clip.addRoundedRectangle (b, 10);
        {
            juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (clip); g.fillAll (over && ! on ? card.brighter (0.06f) : card);
            auto pic = b.withHeight (102); g.setColour (well); g.fillRect (pic);
            if (image.isValid())
            {
                const float s = 97.0f / (float) source.getHeight(), iw = (float) source.getWidth() * s; g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                const auto part = image.getClippedImage (source); g.drawImage (part, juce::Rectangle<float> (b.getCentreX() - iw * 0.5f, 2.5f, iw, 97.0f));
            }
        }
        auto r = b.withTrimmedTop (107).reduced (14, 0); g.setColour (ink); g.setFont (look.font (14, 600)); g.drawText (head, r.removeFromTop (20), left);
        g.setColour (softer); g.setFont (look.font (12)); g.drawText (sub, r.removeFromTop (17), left);
        if (on) { g.setColour (blue); g.drawRoundedRectangle (b.reduced (1), 9, 2); }
    }
    if (hasKeyboardFocus (false)) { g.setColour (white); g.drawRoundedRectangle (b.reduced (1.5f), 6, 1.5f); }
}

//==============================================================================
Panel::Panel (HiFiProcessor& proc, Look& l, std::function<void()> openAudio) : p (proc), look (l),
      fix (l, FlatButton::Kind::toggle, "Corregir monitores"), exporting (l, FlatButton::Kind::toggle, "Apagar al exportar"), own (l, FlatButton::Kind::toggle, "Mi caja"),
      audio (l, FlatButton::Kind::toggle, es ("Audio y latencia")), onAudio (std::move (openAudio))
{
    using K = FlatButton::Kind;
    thumbs = juce::ImageFileFormat::loadFrom (BinaryData::thumbs_jpg, (size_t) BinaryData::thumbs_jpgSize);
    models = juce::ImageFileFormat::loadFrom (BinaryData::models_jpg, (size_t) BinaryData::models_jpgSize);
    for (int i = 0; i < 2; ++i)
    {
        auto* b = modes.add (new FlatButton (look, K::segment, es (i == 0 ? "Emulación" : "Original"))); addAndMakeVisible (b);
        b->setBounds (i == 0 ? juce::Rectangle<int> (176, 18, 92, 28) : juce::Rectangle<int> (268, 18, 78, 28)); b->onClick = [this, i] { set ("on", i == 0 ? 1.0f : 0.0f); };
    }
    for (auto* b : { &fix, &exporting, &own }) addAndMakeVisible (b);
    fix.setBounds (796, 15, 140, 34); exporting.setBounds (946, 15, 142, 34); own.setBounds (1098, 15, 74, 34);
    if (onAudio) { addAndMakeVisible (audio); audio.setBounds (exporting.getBounds()); audio.onClick = onAudio; exporting.setVisible (false); }
    fix.setTooltip (es ("Compensa la respuesta de tus monitores con una medición")); exporting.setTooltip (es ("Al exportar, tu mezcla sale sin la emulación")); own.setTooltip (es ("Usa la medición de tu propia caja"));
    fix.onClick = [this] { curveMenu (true); }; own.onClick = [this] { curveMenu (false); }; exporting.onClick = [this] { set ("export", index ("export") != 0 ? 0.0f : 1.0f); };
    for (int i = 0; i < 6; ++i)
    {
        auto* b = tabs.add (new FlatButton (look, K::tab, es (i < 5 ? categories[i].title : "Modelos armados"))); addAndMakeVisible (b);
        const float w = (1136.0f - 20.0f) / 6.0f; b->setBounds (juce::Rectangle<float> (32.0f + (float) i * (w + 4.0f), 450, w, 46).toNearestInt()); b->onClick = [this, i] { selectTab (i); };
    }
    for (int i = 0; i < 4; ++i)
    {
        const char* n[] = { "Libre", "Estante", "Pared", "Rincón" };
        auto* b = places.add (new FlatButton (look, K::segment, es (n[i]))); addAndMakeVisible (b); b->setBounds (815 + i * 89, 705, 88, 28); b->onClick = [this, i] { set ("place", (float) i); };
    }
    const auto slider = [this] (juce::Slider& s, juce::Label& t, const char* id, const char* title, double lo, double hi, int x)
    {
        s.setLookAndFeel (&look); s.setSliderStyle (juce::Slider::LinearHorizontal); s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); s.setRange (lo, hi, 1); s.setTitle (es (title)); s.setWantsKeyboardFocus (true);
        if (auto* q = p.apvts.getParameter (id)) s.setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
        s.onDragStart = [this, id] { p.apvts.getParameter (id)->beginChangeGesture(); }; s.onDragEnd = [this, id] { p.apvts.getParameter (id)->endChangeGesture(); };
        s.onValueChange = [this, &s, id] { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 ((float) s.getValue())); };
        addAndMakeVisible (s); s.setBounds (x - 9, 702, 378, 34);
        t.setLookAndFeel (&look); t.setEditable (false, true); t.setJustificationType (juce::Justification::centredRight); t.setTooltip (es ("Doble clic para escribir el valor")); addAndMakeVisible (t); t.setBounds (x + 240, 676, 120, 26); t.setBorderSize ({ 0, 4, 0, 0 });
        t.onTextChange = [this, &t, id] { const auto v = t.getText().retainCharacters ("0123456789.,").replaceCharacter (',', '.'); if (v.isNotEmpty()) set (id, v.getFloatValue()); refresh (true); };
    };
    slider (vol, volText, "volume", "Volumen de escucha", 0, 100, 28); slider (lit, litText, "litres", "Tamaño de la caja", 4, 200, 421);
    for (int i = 0; i < points; ++i) { freq[(size_t) i] = 20.0f * std::pow (10.0f, (float) i / (points - 1) * 3.0f); levelIn[(size_t) i] = levelOut[(size_t) i] = -100.0f; }
    setSize (W, H); selectTab (0); refresh (true); startTimerHz (30);
}
Panel::~Panel() { stopTimer(); for (auto* c : { (juce::Component*) &vol, (juce::Component*) &lit, (juce::Component*) &volText, (juce::Component*) &litText }) c->setLookAndFeel (nullptr); }

void Panel::set (const char* id, float plain)
{
    if (auto* q = p.apvts.getParameter (id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (q->getNormalisableRange().snapToLegalValue (plain))); q->endChangeGesture(); }
}

void Panel::selectTab (int t)
{
    tab = t; cards.clear(); const int n = t < 5 ? categories[t].count : 6; const float w = (1144.0f - 10.0f * (float) (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        auto* b = cards.add (new FlatButton (look, FlatButton::Kind::card, es (t < 5 ? categories[t].items[i].name : modelItems[i].name), es (t < 5 ? categories[t].items[i].detail : modelItems[i].detail)));
        if (t < 5) { if (! (t == 2 && i == 0)) b->setImage (thumbs, { i * 260, t * 190, 260, 190 }); } else b->setImage (models, { i * 134, 0, 134, 190 });
        addAndMakeVisible (b); b->setBounds (juce::Rectangle<float> (28.0f + (float) i * (w + 10.0f), 510, w, 152).toNearestInt());
        b->onClick = [this, t, i]
        {
            if (t < 5) { set (categories[t].param, (float) i); if (t == 3) set ("litres", (float) hifi::woofers[i].litres); if (t > 0) set ("own", 0.0f); }
            else { const auto& m = modelItems[i]; set ("tweeter", (float) m.tw); set ("mid", (float) m.md); set ("woofer", (float) m.wf); set ("box", (float) m.bx); set ("litres", (float) m.lit); set ("amp", (float) m.amp); set ("own", 0.0f); }
            set ("on", 1.0f);
        };
    }
    refresh (true);
}

void Panel::curveMenu (bool mon)
{
    juce::PopupMenu m; m.setLookAndFeel (&look); const bool has = p.hasCurve (mon); const char* id = mon ? "fix" : "own";
    m.addItem (1, es (mon ? "Corrección activada" : "Usar mi caja"), has, has && index (id) != 0);
    m.addItem (2, es (mon ? "Cargar medición de mis monitores..." : "Cargar medición de mi caja..."));
    m.addItem (3, es ("Quitar medición"), has);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (mon ? &fix : &own), [safe = juce::Component::SafePointer<Panel> (this), mon, id] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& s = *safe;
        if (r == 1) { s.set (id, s.index (id) != 0 ? 0.0f : 1.0f); }
        if (r == 3) { s.set (id, 0.0f); s.p.clearCurve (mon); s.refresh (true); }
        if (r == 2)
        {
            s.chooser = std::make_unique<juce::FileChooser> (es ("Elegí la medición (texto con frecuencia y dB)"), juce::File(), "*.txt;*.frd;*.csv");
            s.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, mon, id] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (safe == nullptr || ! f.existsAsFile()) return;
                if (f.getSize() < 4 * 1024 * 1024 && safe->p.loadCurve (mon, f.loadFileAsString())) { safe->set (id, 1.0f); safe->message (es (mon ? "Corrección de monitores cargada" : "Medición de tu caja cargada")); safe->refresh (true); }
                else safe->message (es ("Ese archivo no tiene una medición de 200 Hz a 5 kHz o más, con frecuencia y dB por línea"));
            });
        }
    });
}

juce::Image Panel::boxImage (const hifi::Settings& s) const
{
    // un archivo por woofer: 64 pares (inicio, largo) y despues los JPEG
    const std::pair<const char*, int> files[] = { { BinaryData::box0_bin, BinaryData::box0_binSize }, { BinaryData::box1_bin, BinaryData::box1_binSize }, { BinaryData::box2_bin, BinaryData::box2_binSize },
                                                  { BinaryData::box3_bin, BinaryData::box3_binSize }, { BinaryData::box4_bin, BinaryData::box4_binSize }, { BinaryData::box5_bin, BinaryData::box5_binSize } };
    const auto [d, size] = files[s.woofer]; const int i = (s.box * 4 + s.tweeter) * 4 + s.mid;
    const auto a = juce::ByteOrder::littleEndianInt (d + i * 8), n = juce::ByteOrder::littleEndianInt (d + i * 8 + 4);
    return n == 0 || (size_t) a + n > (size_t) size ? juce::Image() : juce::ImageFileFormat::loadFrom (d + a, n);
}

void Panel::updateCurve()
{
    design = hifi::Design::make (shown, juce::jmax (176400.0, shownRate * (shownRate < 60000.0 ? 4.0 : (shownRate < 120000.0 ? 2.0 : 1.0)))); tone = design.tone (0.5);
    for (int i = 0; i < points; ++i) { const double f = freq[(size_t) i]; response[(size_t) i] = shownOn ? (float) (design.magDb (f) + (shown.ownBox ? p.ownBoxDb (f) : 0.0)) : 0.0f; }
    lowest = 0; while (lowest < points - 1 && response[(size_t) lowest] < -6.0f) ++lowest;
    deepBass = shownOn && freq[(size_t) lowest] < deepLimit; if (! deepBass) deepHidden = false;
}

// Un clic en el aviso lo esconde hasta que el equipo vuelva a subir de 50 Hz
void Panel::mouseDown (const juce::MouseEvent& m) { if (deepBass && ! deepHidden && deepNote.contains (m.getPosition())) { deepHidden = true; repaint (graph); } }

void Panel::refresh (bool force)
{
    const auto s = p.settings(); const bool on = index ("on") != 0; const double sr = p.rate;
    fix.setOn (p.hasCurve (true) && index ("fix") != 0); own.setOn (s.ownBox); exporting.setOn (index ("export") != 0);
    if (! force && ! first && s == shown && on == shownOn && juce::approximatelyEqual (sr, shownRate)) return;
    if (first || s.woofer != shown.woofer || s.box != shown.box || s.tweeter != shown.tweeter || s.mid != shown.mid) boxes = boxImage (s);
    shown = s; shownOn = on; shownRate = sr; first = false;
    modes[0]->setOn (on); modes[1]->setOn (! on); for (int i = 0; i < 4; ++i) places[i]->setOn (i == s.place);
    const int sel[] = { s.amp, s.tweeter, s.mid, s.woofer, s.box }, mod = modelOf (s);
    for (int i = 0; i < 6; ++i) { tabs[i]->setOn (i == tab); tabs[i]->setTexts (tabs[i]->head, i < 5 ? es (categories[i].items[sel[i]].name) : es (mod >= 0 ? modelItems[mod].name : "A medida")); }
    for (int i = 0; i < cards.size(); ++i) cards[i]->setOn (tab < 5 ? i == sel[tab] : i == mod);
    if (! vol.isMouseButtonDown()) vol.setValue (s.volume, juce::dontSendNotification);
    if (! lit.isMouseButtonDown()) lit.setValue (s.litres, juce::dontSendNotification);
    if (! volText.isBeingEdited()) volText.setText (juce::String (juce::roundToInt (s.volume)) + " %", juce::dontSendNotification);
    if (! litText.isBeingEdited()) litText.setText (juce::String (juce::roundToInt (s.litres)) + " litros", juce::dontSendNotification);
    updateCurve(); repaint();
}

void Panel::updateSpectrum()
{
    const double sr = p.rate; const int order = sr > 100000.0 ? 15 : (sr > 50000.0 ? 14 : 13), n = 1 << order;
    if (order != fftOrder)
    {
        fftOrder = order; fft = std::make_unique<juce::dsp::FFT> (order); fftA.assign ((size_t) n * 2, 0.0f); window.resize ((size_t) n);
        for (int i = 0; i < n; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n);
    }
    const int end = p.ringPos.load (std::memory_order_acquire); const float bin = (float) (sr / n), k = std::pow (2.0f, 1.0f / 22.0f), scale = 1.0f / (1.5f * (float) (n / 4) * (float) (n / 4));
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto& src = ch == 0 ? p.ringIn : p.ringOut; auto& lev = ch == 0 ? levelIn : levelOut;
        for (int i = 0; i < n; ++i) fftA[(size_t) i] = src[(size_t) ((end - n + i) & (HiFiProcessor::ringSize - 1))] * window[(size_t) i];
        std::fill (fftA.begin() + n, fftA.end(), 0.0f); fft->performFrequencyOnlyForwardTransform (fftA.data(), true);
        std::vector<float>& cum = fftA; double run = 0;                       // potencia acumulada
        for (int i = 0; i <= n / 2; ++i) { run += (double) (fftA[(size_t) i] * fftA[(size_t) i]) * scale; cum[(size_t) i] = (float) run; }
        const auto at = [&] (float f) { const float q = juce::jlimit (0.0f, (float) (n / 2) - 1.0f, f / bin - 0.5f); const int i = (int) q; return cum[(size_t) i] + (cum[(size_t) i + 1] - cum[(size_t) i]) * (q - (float) i); };
        for (int i = 0; i < points; ++i)
        {
            const float f = freq[(size_t) i], half = juce::jmax (f * (k - 1.0f / k) * 0.5f, bin * 1.5f), pw = f + half > (float) sr * 0.5f ? 0.0f : juce::jmax (0.0f, at (f + half) - at (f - half));
            const float d = 10.0f * std::log10 (pw + 1.0e-10f); auto& v = lev[(size_t) i]; v += (d - v) * (d > v ? 0.6f : 0.2f);
        }
    }
}

void Panel::timerCallback()
{
    refresh (false); updateSpectrum(); if (noticeUntil != 0 && juce::Time::getMillisecondCounter() > noticeUntil) { noticeUntil = 0; notice = {}; repaint(); }
    repaint (graph); repaint (350, 14, 440, 36);
}

void Panel::paint (juce::Graphics& g)
{
    const auto left = juce::Justification::centredLeft, right = juce::Justification::centredRight; const auto clip = g.getClipBounds();
    g.fillAll (ground);
    if (clip.getY() < 60)
    {
        g.setColour (white); g.setFont (look.brand (13.0f)); g.drawText ("HiFi Cabinets", 28, 14, 146, 36, left);
        g.setColour (deep); g.fillRoundedRectangle (173, 15, 176, 34, 8);
        const double sr = p.rate; const juce::String bits (p.deviceBits > 0 ? juce::String (p.deviceBits.load()) : juce::String (p.doubleHost ? "64 float" : "32 float"));
        const std::pair<juce::String, juce::String> info[] = { { "Muestreo", juce::String (sr / 1000.0, std::fmod (sr, 1000.0) > 0.5 ? 1 : 0) + " kHz" }, { "Bits", bits }, { "Buffer", p.getBlockSize() > 0 ? juce::String (p.getBlockSize()) : "-" }, { "Latencia", juce::String (1000.0 * p.getLatencySamples() / sr, 1) + " ms" } };
        float x = 362; for (const auto& [a, b] : info)
        {
            const auto f1 = look.font (13), f2 = look.font (13, 600); const float w1 = juce::GlyphArrangement::getStringWidth (f1, a), w2 = juce::GlyphArrangement::getStringWidth (f2, b);
            g.setColour (soft); g.setFont (f1); g.drawText (a, juce::Rectangle<float> (x, 14, w1 + 4, 36), left); g.setColour (white); g.setFont (f2); g.drawText (b, juce::Rectangle<float> (x + w1 + 5, 14, w2 + 6, 36), left); x += w1 + w2 + 19;
        }
    }
    if (boxes.isValid() && ! graph.contains (clip))
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.setOpacity (shownOn ? 1.0f : 0.3f);
        const float z = juce::jlimit (0.92f, 1.04f, 1.0f + 0.1f * std::log10 ((float) (shown.litres / hifi::woofers[shown.woofer].litres))), s = z * 240.0f / (float) boxes.getWidth();
        for (int i = 0; i < 2; ++i)
        {
            const float cx = i == 0 ? 144.0f : 1056.0f, sx = i == 0 ? s : -s;
            juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (i == 0 ? juce::Rectangle<int> (8, 60, 266, 376) : juce::Rectangle<int> (926, 60, 266, 376));
            g.drawImageTransformed (boxes, juce::AffineTransform::scale (sx, s).translated (cx - sx * (float) boxes.getWidth() * 0.5f, 399.0f - s * (float) boxes.getHeight() * 0.95f));
        }
        g.setOpacity (1.0f);
    }
    if (clip.intersects (graph))
    {
        g.setColour (deep); g.fillRoundedRectangle (graph.toFloat(), 12); const int mod = modelOf (shown);
        g.setColour (white); g.setFont (look.font (15, 600)); g.drawText (notice.isNotEmpty() ? notice : es (! shownOn ? "Mezcla original" : shown.ownBox ? "Mi caja" : mod >= 0 ? modelItems[mod].name : "Equipo a medida"), 294, 74, notice.isNotEmpty() ? 612 : 270, 24, left);
        if (notice.isEmpty())
        {
            const std::pair<const char*, Colour> key[] = { { "Respuesta", white }, { "Tu mezcla", Colour (0xff7d868f) }, { "Lo que suena", blue } }; float x = 906; g.setFont (look.font (12));
            for (const auto& [t, c] : key) { const float w = juce::GlyphArrangement::getStringWidth (look.font (12), t); g.setColour (Colour (0xffc3cad1)); g.drawText (t, juce::Rectangle<float> (x - w - 2, 74, w + 4, 24), right); g.setColour (c); g.fillRoundedRectangle (x - w - 24, 85, 16, 2.5f, 1); x -= w + 40; }
        }
        g.setFont (look.font (11));
        for (int d = 12; d >= -60; d -= 12) { const float y = yOf ((float) d); g.setColour (Colour (0xff2a2f35)); g.fillRect (gx, y, gw, 1.0f); g.setColour (soft); g.drawText ((d > 0 ? "+" : "") + juce::String (d), juce::Rectangle<float> (276, y - 8, 36, 16), right); }
        const std::pair<double, const char*> fr[] = { { 20, "20" }, { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" }, { 20000, "20k" } };
        for (const auto& [f, t] : fr) { const float x = xOf (f); if (f > 20 && f < 20000) { g.setColour (Colour (0xff2a2f35)); g.fillRect (x, gy, 1.0f, gh); } g.setColour (soft); g.drawText (t, juce::Rectangle<float> (x - 20, 352, 40, 16), juce::Justification::centred); }
        if (deepBass) { const float x = xOf (freq[(size_t) lowest]); g.setColour (Colour (0xffffc24d).withAlpha (0.13f)); g.fillRect (x, gy, xOf (deepLimit) - x, gh); }
        const auto path = [] (const std::array<float, points>& v) { juce::Path q; for (int i = 0; i < points; ++i) { const float x = gx + (float) i / (points - 1) * gw, y = yOf (v[(size_t) i]); if (i == 0) q.startNewSubPath (x, y); else q.lineTo (x, y); } return q; };
        auto out = path (levelOut); auto fill = out; fill.lineTo (gx + gw, gy + gh); fill.lineTo (gx, gy + gh); fill.closeSubPath();
        const juce::PathStrokeType thin (1.2f, juce::PathStrokeType::curved), mid (1.8f, juce::PathStrokeType::curved);
        g.setColour (blue.withAlpha (0.2f)); g.fillPath (fill); g.setColour (Colour (0xff7d868f)); g.strokePath (path (levelIn), thin); g.setColour (blue); g.strokePath (out, mid); g.setColour (white); g.strokePath (path (response), mid);

        if (deepBass && ! deepHidden)
        {
            const auto n = deepNote.toFloat(); g.setColour (Colour (0xf2242016)); g.fillRoundedRectangle (n, 7); g.setColour (Colour (0xffffc24d).withAlpha (0.55f)); g.drawRoundedRectangle (n.reduced (0.5f), 7, 1);
            const float cx = n.getX() + 17, cy = n.getCentreY(); juce::Path t; t.addTriangle (cx, cy - 7, cx - 8, cy + 6.5f, cx + 8, cy + 6.5f); g.setColour (Colour (0xffffc24d)); g.fillPath (t.createPathWithRoundedCorners (2.0f));
            g.setColour (deep); g.fillRect (cx - 0.8f, cy - 2.5f, 1.6f, 4.6f); g.fillRect (cx - 0.8f, cy + 3.2f, 1.6f, 1.6f);
            g.setColour (ink); g.setFont (look.font (13)); g.drawText (es ("Este equipo baja de 50 Hz. Si tus monitores físicos no llegan, no lo vas a escuchar."), n.withTrimmedLeft (32).withTrimmedRight (6), left);
        }
        const auto state = [] (float v, const char* bad) { return v > 1.0f ? std::pair (es (bad), Colour (0xffff7a6b)) : v > 0.6f ? std::pair (es ("Exigido"), Colour (0xffffc24d)) : std::pair (es ("Cómodo"), white); };
        const auto a = state (p.ampPeak, "Recortando"), w = state (shown.ownBox ? 0.0f : p.wooferPeak.load(), "Al límite"); const juce::String nd ("n/d");
        const std::tuple<const char*, juce::String, Colour, int> reads[] = { { "Graves desde", shownOn ? (lowest == 0 ? "20 Hz o menos" : juce::String (juce::roundToInt (freq[(size_t) lowest])) + " Hz") : nd, deepBass ? Colour (0xffffc24d) : white, 294 },
            { "Distorsión a 100 Hz", shownOn ? juce::String (tone.thd * 100.0, 2) + " %" : nd, white, 428 }, { "Armónico principal", shownOn ? (tone.h2 > tone.h3 ? "H2, par" : "H3, impar") : nd, white, 570 },
            { "Amplificador", shownOn ? a.first : nd, shownOn ? a.second : white, 704 }, { "Woofer", shownOn ? w.first : nd, shownOn ? w.second : white, 822 } };
        for (const auto& [t, v, c, x] : reads) { g.setColour (soft); g.setFont (look.font (12)); g.drawText (es (t), x, 380, 130, 16, left); g.setColour (c); g.setFont (look.font (17, 600)); g.drawText (v, x, 397, 130, 24, left); }
    }
    if (clip.getBottom() > 440)
    {
        g.setColour (deep); g.fillRoundedRectangle (28, 446, 1144, 54, 10); g.fillRoundedRectangle (812, 702, 360, 34, 8);
        g.setColour (ink); g.setFont (look.font (13)); g.drawText ("Volumen de escucha", 28, 678, 220, 22, left); g.drawText (es ("Tamaño de la caja"), 421, 678, 220, 22, left); g.drawText (es ("Ubicación"), 812, 678, 220, 22, left);
        look.drawBrand (g, 28, 742); g.setColour (soft); g.setFont (look.font (12)); g.drawText ("v" JucePlugin_VersionString, 1072, 748, 100, 18, right);
    }
}

//==============================================================================
HiFiEditor::HiFiEditor (HiFiProcessor& q) : AudioProcessorEditor (q), proc (q), panel (q, look)
{
    const int w = proc.editorW.get();   // antes de fijar los limites, que ya disparan un resized
    setLookAndFeel (&look); addAndMakeVisible (panel); setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) Panel::W / Panel::H); setResizeLimits (720, 468, 2400, 1560);
    setSize (w, juce::roundToInt (w * (double) Panel::H / Panel::W));
}
HiFiEditor::~HiFiEditor() { setLookAndFeel (nullptr); }
void HiFiEditor::resized() { panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / Panel::W)); proc.editorW = getWidth(); }
