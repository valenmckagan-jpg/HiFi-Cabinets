#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "Loopback.h"
#include "Measure.h"

// Audio de la aplicacion: entradas de la placa o sonido de Windows, analisis, emulacion y mediciones.
class AppEngine final : public juce::AudioIODeviceCallback
{
public:
    enum Mode { inputs = 0, analyse = 1, listen = 2 };
    static constexpr int maxChannels = 64;

    AppEngine();
    ~AppEngine() override;
    void open (juce::PropertiesFile*);
    void save (juce::PropertiesFile&);
    void setMode (int);
    void setSource (const juce::String& id);          // salida de Windows que se captura
    int mode() const { return modeNow; }

    // medicion por la placa: reproduce y graba a la vez
    void play (std::vector<float> signal, double extraSeconds);
    void cancel() { playing = false; }
    bool busy() const { return playing; }
    void resetGlitches() { glitches = 0; load = 0; }

    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override { live = false; }
    void audioDeviceError (const juce::String& e) override { const juce::ScopedLock sl (errorLock); error = e; }
    void prepare (double fs, int block);

    juce::AudioDeviceManager devices;
    HiFiProcessor proc;
    ClockBridge bridge;
    Loopback capture;
    juce::String source;
    std::atomic<int> channel { 0 }, glitches { 0 };
    std::atomic<bool> stereo { true }, monitor { false }, live { false }, playing { false };
    std::atomic<float> load { 0 }, peak[2] {}, rms[2] {};
    std::array<std::atomic<float>, maxChannels> inPeak {};
    std::vector<float> sent, got;                      // validos cuando busy() es falso
    int simulatedInputs = 0;                           // solo para las pruebas
    juce::CriticalSection errorLock; juce::String error;

private:
    std::atomic<int> modeNow { analyse }; std::atomic<int> position { 0 };
    juce::AudioBuffer<float> work; double fs = 48000; juce::int64 lastTicks = 0;
};
