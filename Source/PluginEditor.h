#pragma once

#include "PluginProcessor.h"
#include "FeuLookAndFeel.h"

inline juce::String T (const char* utf8) { return juce::String (juce::CharPointer_UTF8 (utf8)); }

//==============================================================================
// Potard + nom + attachement au parametre
struct Knob
{
    Knob (juce::AudioProcessorValueTreeState& s, const char* paramId, const juce::String& name,
          const juce::String& helpText, bool expertOnly = false);

    juce::Slider slider;
    juce::Label  label;
    bool expert;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// Carte d'un module : LED on/off, titre, mode optionnel, potards
class ModuleCard : public juce::Component
{
public:
    ModuleCard (juce::AudioProcessorValueTreeState& s, const juce::String& title, const char* powerId,
                const juce::String& helpText, int units);

    Knob& addKnob (const char* paramId, const juce::String& name, const juce::String& helpText, bool expert = false);
    void  addModeSelector (const char* paramId, const juce::StringArray& items, const juce::String& helpText);
    void  setExpert (bool e) { expertMode = e; resized(); }
    void  refreshEnabled();

    std::function<float()> gainReductionSource;   // pour le compresseur
    const int units;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::AudioProcessorValueTreeState& state;
    juce::String title;
    juce::ToggleButton power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
    std::unique_ptr<juce::ComboBox> mode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    std::vector<std::unique_ptr<Knob>> knobs;
    bool expertMode = false;
};

//==============================================================================
// Vumetre vertical a LED
class LedMeter : public juce::Component
{
public:
    void setLevel (float linear);
    void paint (juce::Graphics&) override;
private:
    float level = 0.0f, hold = 0.0f;
    int holdFrames = 0;
};

//==============================================================================
class BraiseEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BraiseEditor (BraiseProcessor&);
    ~BraiseEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void buildBackground();
    void layoutRow (juce::Rectangle<int> area, std::initializer_list<ModuleCard*> cards);
    static void drawLogo (juce::Graphics&, juce::Point<float> centre);

    BraiseProcessor& proc;
    FeuLookAndFeel lnf;
    juce::Image background;

    juce::ComboBox sourceBox, presetBox;
    juce::Label sourceLabel, presetLabel;
    juce::TextButton expertButton { "EXPERT" };
    juce::TextButton autoButton { "AUTO" };
    juce::String autoMessage;
    int autoMessageFrames = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sourceAtt;

    ModuleCard gateCard, hpfCard, eqCard, deessCard, compCard, warmCard, delayCard, revCard;
    std::vector<ModuleCard*> cards;

    std::unique_ptr<Knob> inKnob, outKnob;
    LedMeter inMeter, outMeter;
    juce::ToggleButton limitButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limitAtt;
    juce::Rectangle<int> leftCol, rightCol, helpArea, clipLedArea;
    int clipHold = 0;
    juce::String helpText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BraiseEditor)
};
