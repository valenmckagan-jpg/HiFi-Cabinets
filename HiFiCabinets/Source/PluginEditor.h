#pragma once
#include <functional>
#include "PluginProcessor.h"

juce::String es (const char* utf8);

struct Look : juce::LookAndFeel_V4
{
    Look();
    juce::Font font (float px, int weight = 400) const;
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override { return regular; }
    juce::Font getPopupMenuFont() override { return font (15.0f, 500); }
    juce::Font getLabelFont (juce::Label&) override { return font (16.0f, 600); }
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 9; }
    juce::Font brand (float px) const { return juce::Font (juce::FontOptions (michroma).withPointHeight (px)); }
    void drawBrand (juce::Graphics&, float x, float y) const;     // logotipo de Nostalgic Plugins
    juce::Typeface::Ptr regular, medium, semi, michroma;
};

struct FlatButton final : juce::Button
{
    enum class Kind { segment, toggle, tab, card, option, primary };
    FlatButton (Look& l, Kind k, const juce::String& title, const juce::String& detail = {});
    void paintButton (juce::Graphics&, bool, bool) override;
    void setTexts (const juce::String& t, const juce::String& d) { if (t != head || d != sub) { head = t; sub = d; setTitle (t + (d.isEmpty() ? "" : ", " + d)); repaint(); } }
    void setImage (const juce::Image& i, juce::Rectangle<int> src) { image = i; source = src; }
    void setOn (bool b) { if (b != on) { on = b; setToggleState (b, juce::dontSendNotification); repaint(); } }
    Look& look; Kind kind; juce::String head, sub; juce::Image image; juce::Rectangle<int> source; bool on = false;
};

class Panel final : public juce::Component, private juce::Timer
{
public:
    Panel (HiFiProcessor&, Look&, std::function<void()> openAudio = {});
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    static constexpr int W = 1200, H = 780;

private:
    void timerCallback() override;
    void refresh (bool force);
    void updateSpectrum();
    void updateCurve();
    void selectTab (int);
    void curveMenu (bool monitors);
    void set (const char* id, float plain);
    int index (const char* id) const { return (int) p.apvts.getRawParameterValue (id)->load(); }
    juce::Image boxImage (const hifi::Settings&) const;
    void message (const juce::String& t) { notice = t; noticeUntil = juce::Time::getMillisecondCounter() + 6000; repaint(); }

    HiFiProcessor& p; Look& look;
    juce::OwnedArray<FlatButton> modes, tabs, cards, places;
    FlatButton fix, exporting, own, audio;
    std::function<void()> onAudio;
    juce::Slider vol, lit; juce::Label volText, litText;
    juce::Image thumbs, models, boxes;
    juce::String notice; juce::uint32 noticeUntil = 0;
    int tab = 0; hifi::Settings shown; bool shownOn = true, first = true; double shownRate = 0;
    hifi::Design design; hifi::Design::Tone tone {};

    static constexpr int points = 260;
    static constexpr float deepLimit = 50.0f;                    // por debajo, muchos monitores ya no llegan
    int lowest = 0; bool deepBass = false, deepHidden = false;
    juce::Rectangle<int> deepNote { 330, 312, 562, 28 };
    std::array<float, points> freq {}, response {}, levelIn {}, levelOut {};
    std::vector<float> fftA, window; std::unique_ptr<juce::dsp::FFT> fft; int fftOrder = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<int> graph { 276, 64, 648, 368 };
};

class HiFiEditor final : public juce::AudioProcessorEditor
{
public:
    explicit HiFiEditor (HiFiProcessor&);
    ~HiFiEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1a1d21)); }
private:
    HiFiProcessor& proc; Look look; Panel panel;
};
