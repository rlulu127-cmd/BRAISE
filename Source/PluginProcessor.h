#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <functional>

//==============================================================================
// Braise — tranche tout-en-un voix & guitare
// Chaine : Entree > Gate > Coupe-bas > EQ 3 bandes > De-esser > Compresseur
//          > Chaleur > Delay > Reverb > Sortie > Limiteur
//==============================================================================
class BraiseProcessor : public juce::AudioProcessor
{
public:
    BraiseProcessor();
    ~BraiseProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Braise"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    // Presets usine
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray sourceNames();
    static juce::StringArray compModeNames();
    static juce::StringArray reverbModeNames();

    juce::AudioProcessorValueTreeState apvts;

    // Infos pour l'interface (lues par le timer de l'editeur)
    std::atomic<float> inputPeak  { 0.0f };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> compGainReductionDb { 0.0f };
    std::atomic<bool>  clipped { false };

    // Auto-calibrage : ecoute 5 s puis propose entree / gate / compression
    enum AutoState { autoIdle = 0, autoListening, autoReady, autoFailed };
    void startAutoCalibration() { autoStartRequest.store (true); }
    std::atomic<int>   autoState    { autoIdle };
    std::atomic<float> autoProgress { 0.0f };
    std::atomic<float> autoInGain { 0.0f }, autoGate { -60.0f }, autoComp { 45.0f };

private:
    void autoCalibrationStep (const juce::AudioBuffer<float>& raw, int ch, int n);
    std::atomic<bool> autoStartRequest { false };
    std::array<int, 121> autoHist {};
    float autoPeak = 0.0f;
    juce::int64 autoDone = 0, autoTotal = 1;

    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    bool  on (const char* id) const { return p (id) > 0.5f; }

    void updateEq (int source, float low, float mid, float high);

    double sr = 44100.0;
    int    numCh = 2;
    int    currentProgram = 0;

    using IIRDup = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                  juce::dsp::IIR::Coefficients<float>>;

    juce::dsp::NoiseGate<float>              gate;
    juce::dsp::StateVariableTPTFilter<float> hpf;
    IIRDup eqLow, eqMid, eqHigh;
    float lastEq[4] { -1000.f, -1000.f, -1000.f, -1000.f };

    // De-esser (bande haute compressee)
    juce::dsp::LinkwitzRileyFilter<float> deessSplit;
    float deessEnv = 0.0f;
    int   lastDeessSource = -1;

    juce::dsp::Compressor<float> comp;
    juce::AudioBuffer<float> dryBuffer, wetBuffer;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> echo { 192000 };
    juce::SmoothedValue<float> echoTimeSmoothed;
    float echoLp[2] { 0.0f, 0.0f };

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> preDelay { 192000 };
    juce::dsp::Reverb reverb;
    juce::dsp::StateVariableTPTFilter<float> revHp, revLp;

    juce::dsp::Limiter<float> limiter;
    juce::SmoothedValue<float> inGainSm, outGainSm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BraiseProcessor)
};
