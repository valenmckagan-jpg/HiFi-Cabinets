#pragma once
#include "../Source/PluginEditor.h"
#include "AppEngine.h"

struct AppLook : Look
{
    AppLook();
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (14.0f, 500); }
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (10, 1, b.getWidth() - 38, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); }
};

class AudioPage final : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    AudioPage (AppEngine&, AppLook&, std::function<void()> goHome);
    ~AudioPage() override;
    void paint (juce::Graphics&) override;

private:
    struct Channels final : juce::Component
    {
        Channels (AudioPage& o) : page (o) {}
        void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; int rows() const; juce::String name (int row) const;
        AudioPage& page;
    };
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { fill(); }
    void fill();
    void fillOutputs();
    void change (std::function<void (juce::AudioDeviceManager::AudioDeviceSetup&)>);
    void startLatency();
    void latencyStep();
    void micMenu();
    void finishMic();
    juce::String windowsWarning() const;

    AppEngine& e; AppLook& look;
    FlatButton home, here, stereo, mono, monitor, panel, fixLatency, mic, soundSettings; juce::OwnedArray<FlatButton> modes;
    juce::ComboBox type, output, input, rate, buffer, windowsOut; Channels channels { *this }; juce::Viewport view;
    std::vector<WindowsOutput> outs; juce::String latencyText, defaultOut; bool filling = false; int ticks = 0;
    enum class Job { none, settle, watch, ping, mic } job = Job::none; juce::Array<int> tryList; int tryIndex = 0; bool warmed = false; juce::uint32 due = 0; bool micForMonitors = true; double measuredMs = -1; int lastWidthRows = -1;
};
