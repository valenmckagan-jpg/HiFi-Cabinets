#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Curve.h"
#include "Engine.h"

class HiFiProcessor final : public juce::AudioProcessor
{
public:
    HiFiProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override  { run (b, false); }
    void processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run (b, false); }
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override  { run (b, true); }
    void processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run (b, true); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.25; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Inicial"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    hifi::Settings settings() const;
    // curvas cargadas por el usuario; se usan desde el hilo de la interfaz
    bool loadCurve (bool forMonitors, const juce::String& text);
    void clearCurve (bool forMonitors);
    bool hasCurve (bool forMonitors) const;
    double ownBoxDb (double f) const;

    juce::AudioProcessorValueTreeState apvts;
    juce::Atomic<int> editorW { 1200 };

    // datos para la pantalla
    static constexpr int ringSize = 1 << 17;
    std::vector<float> ringIn, ringOut;
    std::atomic<int> ringPos { 0 };
    std::atomic<float> ampPeak { 0 }, wooferPeak { 0 };
    std::atomic<double> rate { 48000.0 };
    std::atomic<bool> doubleHost { false };
    std::atomic<int> deviceBits { 0 };          // solo en la aplicacion: bits de la placa

private:
    template <typename T> void run (juce::AudioBuffer<T>&, bool hostBypass);
    void rebuildConvolvers();

    std::unique_ptr<juce::dsp::Oversampling<double>> over;
    juce::AudioBuffer<double> dry, wet, fade;
    juce::AudioBuffer<float> conv;
    std::array<hifi::Channel, 2> chain, chainNext;
    hifi::Design design, designNext;
    hifi::Settings current;
    int fadeLeft = 0, fadeLen = 1, warmLen = 0, wakeLeft = 0, wakeLen = 0, latency = 0, delayPos = 0;
    bool wasActive = false, wasFixing = false;
    juce::AudioBuffer<double> delay;
    juce::SmoothedValue<double> wetMix, fixMix;
    juce::dsp::Convolution boxConv, monConv;
    juce::CriticalSection curveLock;
    Curve boxCurve, monCurve;
    juce::String boxText, monText;
    std::atomic<bool> haveBox { false }, haveMon { false };
    std::atomic<float>*pOn, *pAmp, *pTw, *pMid, *pWf, *pBox, *pPlace, *pLit, *pVol, *pFix, *pExport, *pOwn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HiFiProcessor)
};
