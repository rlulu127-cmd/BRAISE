#include "PluginEditor.h"

namespace
{
    const char* helpKey = "feuHelp";
    void setHelp (juce::Component& c, const juce::String& t) { c.getProperties().set (helpKey, t); }
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const char* paramId, const juce::String& name,
            const juce::String& helpText, bool expertOnly)
    : expert (expertOnly)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setDoubleClickReturnValue (true, s.getParameter (paramId)->convertFrom0to1 (
                                                s.getParameter (paramId)->getDefaultValue()));
    label.setText (name, juce::dontSendNotification);
    label.setFont (Feu::font (12.5f, true));
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, expert ? Feu::amber.withAlpha (0.85f) : Feu::cream);
    setHelp (slider, helpText);
    setHelp (label, helpText);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, paramId, slider);
}

//==============================================================================
ModuleCard::ModuleCard (juce::AudioProcessorValueTreeState& s, const juce::String& t, const char* powerId,
                        const juce::String& helpText, int u)
    : units (u), state (s), title (t)
{
    addAndMakeVisible (power);
    setHelp (power, T ("Allume / éteint ce module. ") + helpText);
    setHelp (*this, helpText);
    powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, powerId, power);
}

Knob& ModuleCard::addKnob (const char* paramId, const juce::String& name, const juce::String& helpText, bool expert)
{
    knobs.push_back (std::make_unique<Knob> (state, paramId, name, helpText, expert));
    auto& k = *knobs.back();
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    return k;
}

void ModuleCard::addModeSelector (const char* paramId, const juce::StringArray& items, const juce::String& helpText)
{
    mode = std::make_unique<juce::ComboBox>();
    for (int i = 0; i < items.size(); ++i)
        mode->addItem (items[i], i + 1);
    setHelp (*mode, helpText);
    addAndMakeVisible (*mode);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramId, *mode);
}

void ModuleCard::refreshEnabled()
{
    const float a = power.getToggleState() ? 1.0f : 0.4f;
    for (auto& k : knobs)
        if (k->slider.getAlpha() != a) { k->slider.setAlpha (a); k->label.setAlpha (a); }
    if (mode != nullptr && mode->getAlpha() != a) mode->setAlpha (a);
}

void ModuleCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0, 3), 10.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xe0241810), 0, 0,
                                             juce::Colour (0xe00f0905), 0, (float) getHeight(), false));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour ((power.getToggleState() ? Feu::amber : Feu::creamDim).withAlpha (0.35f));
    g.drawRoundedRectangle (r, 10.0f, 1.2f);

    g.setColour (power.getToggleState() ? Feu::cream : Feu::creamDim);
    g.setFont (Feu::font (13.5f, true));
    g.drawFittedText (title.toUpperCase(), 34, 6, getWidth() - 40, 20, juce::Justification::centredLeft, 1, 0.85f);

    // Barre de reduction de gain (compresseur)
    if (gainReductionSource && power.getToggleState())
    {
        const float gr = juce::jlimit (0.0f, 20.0f, -gainReductionSource());
        auto bar = juce::Rectangle<float> (12.0f, (float) getHeight() - 16.0f, (float) getWidth() - 24.0f, 6.0f);
        g.setColour (Feu::ledOff);
        g.fillRoundedRectangle (bar, 3.0f);
        auto fill = bar.withWidth (bar.getWidth() * gr / 20.0f);
        g.setGradientFill (juce::ColourGradient (Feu::glow, bar.getX(), 0, Feu::ember, bar.getRight(), 0, false));
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (Feu::creamDim);
        g.setFont (Feu::font (10.5f));
        g.drawText (T ("compression : -") + juce::String (gr, 1) + " dB",
                    bar.translated (0, -14).withHeight (12).toNearestInt(), juce::Justification::centredLeft);
    }
}

void ModuleCard::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto top = r.removeFromTop (22);
    power.setBounds (top.removeFromLeft (22));
    r.removeFromTop (4);

    if (mode != nullptr)
    {
        mode->setBounds (r.removeFromTop (26).reduced (2, 0));
        r.removeFromTop (6);
    }
    if (gainReductionSource)
        r.removeFromBottom (24);

    std::vector<Knob*> visible;
    for (auto& k : knobs)
    {
        const bool show = ! k->expert || expertMode;
        k->slider.setVisible (show);
        k->label.setVisible (show);
        if (show) visible.push_back (k.get());
    }
    if (visible.empty()) return;

    const int slotW = r.getWidth() / juce::jmax (1, (int) visible.size());
    const int knobD = juce::jmin (slotW - 6, r.getHeight() - 40, 96);
    const int blockH = 18 + knobD + 18;
    auto area = r.withSizeKeepingCentre (slotW * (int) visible.size(), blockH);

    for (auto* k : visible)
    {
        auto slot = area.removeFromLeft (slotW);
        k->label.setBounds (slot.removeFromTop (18));
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (80, slotW - 4), 18);
        k->slider.setBounds (slot.withSizeKeepingCentre (slotW, knobD + 18));
    }
}

//==============================================================================
void LedMeter::setLevel (float linear)
{
    level = juce::jmax (linear, level * 0.82f);
    if (level >= hold) { hold = level; holdFrames = 40; }
    else if (--holdFrames < 0) hold *= 0.92f;
    repaint();
}

void LedMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 6.0f);
    r.reduce (5.0f, 6.0f);

    constexpr int segments = 22;
    const float segH = r.getHeight() / segments;
    const float db   = juce::Decibels::gainToDecibels (level, -60.0f);
    const float hdb  = juce::Decibels::gainToDecibels (hold, -60.0f);
    auto toPos = [] (float d) { return juce::jlimit (0.0f, 1.0f, (d + 48.0f) / 48.0f); };
    const int lit  = juce::roundToInt (toPos (db) * segments);
    const int hseg = juce::jlimit (0, segments - 1, (int) (toPos (hdb) * segments) - 1);

    for (int i = 0; i < segments; ++i)
    {
        auto seg = juce::Rectangle<float> (r.getX(), r.getBottom() - (i + 1) * segH, r.getWidth(), segH - 2.0f);
        const float t = (float) i / (segments - 1);
        auto col = t > 0.88f ? juce::Colour (0xffff2a1a) : (t > 0.7f ? Feu::ember : Feu::amber);
        const bool onSeg = i < lit || (i == hseg && hold > 0.003f);
        g.setColour (onSeg ? col : col.withAlpha (0.10f));
        g.fillRoundedRectangle (seg, 2.0f);
    }
}

//==============================================================================
BraiseEditor::BraiseEditor (BraiseProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      gateCard  (p.apvts, "Gate", "gateOn",
                 T ("Gate : coupe le souffle et les bruits entre les phrases. Montez le seuil si ça respire encore."), 1),
      hpfCard   (p.apvts, "Coupe-bas", "hpfOn",
                 T ("Coupe-bas : enlève les grondements, les pops et le pied qui tape. 80-120 Hz, c'est le bon coin."), 1),
      eqCard    (p.apvts, "Egaliseur", "eqOn",
                 T ("Égaliseur 3 bandes : les fréquences s'adaptent à la source choisie en haut."), 3),
      deessCard (p.apvts, "De-esser", "deessOn",
                 T ("De-esser : adoucit les « sss » de la voix (et les grincements de cordes sur la guitare)."), 1),
      compCard  (p.apvts, "Compresseur", "compOn",
                 T ("Compresseur : rend le niveau plus régulier. Choisissez un mode, puis dosez. Le gain est compensé tout seul."), 2),
      warmCard  (p.apvts, "Chaleur", "warmOn",
                 T ("Chaleur : légère saturation façon lampe, pour un son plus rond et plus présent."), 1),
      delayCard (p.apvts, "Echo", "delayOn",
                 T ("Écho : répétition douce derrière la voix. À petite dose, c'est magique."), 2),
      revCard   (p.apvts, "Reverb", "revOn",
                 T ("Reverb : place le son dans une pièce. Choisissez la pièce, puis dosez."), 2)
{
    setLookAndFeel (&lnf);

    // ---- En-tete
    sourceLabel.setText ("SOURCE", juce::dontSendNotification);
    presetLabel.setText ("PRESET", juce::dontSendNotification);
    for (auto* l : { &sourceLabel, &presetLabel })
    {
        l->setFont (Feu::font (11.0f, true));
        l->setColour (juce::Label::textColourId, Feu::creamDim);
        addAndMakeVisible (*l);
    }

    auto srcNames = BraiseProcessor::sourceNames();
    for (int i = 0; i < srcNames.size(); ++i) sourceBox.addItem (srcNames[i], i + 1);
    sourceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "source", sourceBox);
    setHelp (sourceBox, T ("Source : Voix + Guitare pour un seul micro, ou Voix seule / Guitare seule si vous enregistrez en deux fois."));
    addAndMakeVisible (sourceBox);

    for (int i = 0; i < p.getNumPrograms(); ++i) presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    setHelp (presetBox, T ("Presets : un point de départ tout prêt. Ensuite, ajustez à l'oreille."));
    addAndMakeVisible (presetBox);

    expertButton.setClickingTogglesState (true);
    expertButton.onClick = [this] { for (auto* c : cards) c->setExpert (expertButton.getToggleState()); };
    setHelp (expertButton, T ("Expert : affiche les réglages fins (mix du compresseur, temps de l'écho, taille de la reverb...)."));
    addAndMakeVisible (expertButton);

    autoButton.onClick = [this]
    {
        if (proc.autoState.load() != BraiseProcessor::autoListening)
            proc.startAutoCalibration();
    };
    setHelp (autoButton, T ("Auto : cliquez, puis jouez et chantez normalement 5 secondes. Le plugin règle l'entrée, le gate et le compresseur."));
    autoButton.setColour (juce::TextButton::buttonColourId, Feu::amber.darker (0.25f));
    autoButton.setColour (juce::TextButton::textColourOffId, Feu::woodDark);
    addAndMakeVisible (autoButton);

    // ---- Modules
    gateCard.addKnob ("gateThresh", "Seuil", T ("Seuil du gate : plus haut = coupe plus de bruit (attention à ne pas couper la fin des phrases)."));
    hpfCard.addKnob ("hpfFreq", T ("Fréquence"), T ("Fréquence de coupure : tout ce qui est en dessous est retiré."));
    eqCard.addKnob ("eqLow",  "Graves",  T ("Graves : corps et rondeur. Baissez si c'est boueux."));
    eqCard.addKnob ("eqMid",  T ("Médiums"), T ("Médiums : présence de la voix, ou « effet boîte » de la guitare (à baisser souvent)."));
    eqCard.addKnob ("eqHigh", "Aigus",   T ("Aigus : brillance et air. Montez doucement."));
    deessCard.addKnob ("deessAmt", "Dose", T ("Dose du de-esser : montez jusqu'à ce que les « sss » ne piquent plus."));
    compCard.addModeSelector ("compMode", BraiseProcessor::compModeNames(),
                              T ("Modes : Doux (naturel), Voix pop (voix devant), Punch guitare (attaque des cordes préservée), Lissé live (très régulier)."));
    compCard.addKnob ("compAmt", "Dose", T ("Dose de compression : la barre du bas montre combien ça compresse. 3 à 6 dB, c'est déjà bien."));
    compCard.addKnob ("compMix", "Mix", T ("Mix (expert) : mélange son compressé et son naturel. 100 % = tout compressé."), true);
    compCard.gainReductionSource = [this] { return proc.compGainReductionDb.load(); };
    warmCard.addKnob ("warmAmt", "Dose", T ("Dose de chaleur : 20-30 % pour arrondir, plus pour un côté vintage."));
    delayCard.addKnob ("delayMix", "Dose", T ("Dose d'écho : 10-15 % suffisent sur une voix."));
    delayCard.addKnob ("delayTime", "Temps", T ("Temps (expert) : écart entre les répétitions."), true);
    delayCard.addKnob ("delayFb", "Retour", T ("Retour (expert) : nombre de répétitions."), true);
    revCard.addModeSelector ("revMode", BraiseProcessor::reverbModeNames(),
                             T ("Pièces : Chambre (intime), Salle (concert), Plate (classique voix), Église (immense), Spring (vintage)."));
    revCard.addKnob ("revMix", "Dose", T ("Dose de reverb : 15-30 % en général. Trop, et la voix s'éloigne."));
    revCard.addKnob ("revSize", "Taille", T ("Taille (expert) : longueur de la queue de reverb."), true);
    revCard.addKnob ("revTone", T ("Tonalité"), T ("Tonalité (expert) : à gauche plus sombre, à droite plus brillante."), true);

    cards = { &gateCard, &hpfCard, &eqCard, &deessCard, &compCard, &warmCard, &delayCard, &revCard };
    for (auto* c : cards) addAndMakeVisible (*c);

    // ---- Entree / sortie
    inKnob  = std::make_unique<Knob> (p.apvts, "inGain",  T ("ENTRÉE"), T ("Entrée : réglez pour que le vumètre danse dans l'orange sans toucher le rouge."));
    outKnob = std::make_unique<Knob> (p.apvts, "outGain", "SORTIE", T ("Sortie : volume final. Le limiteur empêche toute saturation."));
    for (auto* k : { inKnob.get(), outKnob.get() })
    {
        k->label.setFont (Feu::font (13.0f, true));
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
    }
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);
    setHelp (inMeter,  T ("Niveau d'entrée."));
    setHelp (outMeter, T ("Niveau de sortie. La LED CLIP s'allume si ça sature."));
    limitAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "limitOn", limitButton);
    setHelp (limitButton, T ("Limiteur de sécurité : laissez-le allumé, il évite toute saturation."));
    addAndMakeVisible (limitButton);

    helpText = T ("Survolez un bouton pour savoir à quoi il sert.  Double-clic sur un potard = valeur par défaut.");
    setSize (1040, 640);
    startTimerHz (30);
}

BraiseEditor::~BraiseEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void BraiseEditor::timerCallback()
{
    inMeter.setLevel (proc.inputPeak.exchange (0.0f));
    outMeter.setLevel (proc.outputPeak.exchange (0.0f));

    if (proc.clipped.exchange (false)) clipHold = 45;
    else if (clipHold > 0)             --clipHold;

    for (auto* c : cards) c->refreshEnabled();
    compCard.repaint();

    // ---- Auto-calibrage
    const int st = proc.autoState.load();
    if (st == BraiseProcessor::autoListening)
    {
        const int left = juce::jmax (1, (int) std::ceil (5.0f * (1.0f - proc.autoProgress.load())));
        autoButton.setButtonText (T ("ÉCOUTE ") + juce::String (left) + "s");
        autoMessage = T ("Auto : jouez et chantez normalement, comme pour un vrai morceau...");
        autoMessageFrames = 2;
        repaint (autoButton.getBounds().expanded (2, 8));
    }
    else if (st == BraiseProcessor::autoReady || st == BraiseProcessor::autoFailed)
    {
        auto setP = [this] (const char* id, float v)
        {
            if (auto* rp = proc.apvts.getParameter (id))
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->convertTo0to1 (v));
                rp->endChangeGesture();
            }
        };
        if (st == BraiseProcessor::autoReady)
        {
            const float in = proc.autoInGain.load(), gt = proc.autoGate.load(), cp = proc.autoComp.load();
            setP ("inGain", in);       setP ("gateThresh", gt);  setP ("compAmt", cp);
            setP ("gateOn", 1.0f);     setP ("compOn", 1.0f);
            autoMessage = T ("Auto terminé : entrée ") + (in > 0 ? "+" : "") + juce::String (in, 1)
                        + T (" dB, gate ") + juce::String (juce::roundToInt (gt))
                        + T (" dB, compression ") + juce::String (juce::roundToInt (cp)) + " %. Ajustez à l'oreille si besoin.";
        }
        else
            autoMessage = T ("Auto : aucun son détecté. Vérifiez que le micro est branché et la piste armée, puis relancez.");

        autoMessageFrames = 30 * 8;
        autoButton.setButtonText ("AUTO");
        proc.autoState.store (BraiseProcessor::autoIdle);
        repaint (autoButton.getBounds().expanded (2, 8));
    }

    // Aide contextuelle : on remonte depuis le composant sous la souris
    juce::String newHelp;
    if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
        for (auto* walk = c; walk != nullptr && walk != this; walk = walk->getParentComponent())
            if (walk->getProperties().contains (helpKey)) { newHelp = walk->getProperties()[helpKey].toString(); break; }

    if (autoMessageFrames > 0)
    {
        --autoMessageFrames;
        if (newHelp.isEmpty()) newHelp = autoMessage;
    }
    if (newHelp.isEmpty())
        newHelp = T ("Survolez un bouton pour savoir à quoi il sert.  Double-clic sur un potard = valeur par défaut.");
    if (newHelp != helpText) { helpText = newHelp; repaint (helpArea); }

    repaint (clipLedArea);
}

//==============================================================================
void BraiseEditor::buildBackground()
{
    const int w = getWidth(), h = getHeight();
    background = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (background);
    juce::Random rnd (1984);

    // Planches de bois horizontales
    const int plankH = 80;
    for (int y = 0, i = 0; y < h; y += plankH, ++i)
    {
        auto base = (i % 2 == 0 ? Feu::woodMid : Feu::woodMid.darker (0.15f));
        g.setGradientFill (juce::ColourGradient (base.brighter (0.08f), 0, (float) y,
                                                 base.darker (0.25f), 0, (float) (y + plankH), false));
        g.fillRect (0, y, w, plankH);

        for (int l = 0; l < 26; ++l)
        {
            juce::Path grain;
            float gy = (float) y + rnd.nextFloat() * plankH;
            grain.startNewSubPath (0, gy);
            for (int x = 0; x <= w; x += 40)
                grain.lineTo ((float) x, gy + std::sin ((float) x * 0.008f + (float) l) * 2.5f + rnd.nextFloat() * 1.2f);
            g.setColour ((rnd.nextBool() ? Feu::woodLight : Feu::woodDark).withAlpha (0.10f + rnd.nextFloat() * 0.12f));
            g.strokePath (grain, juce::PathStrokeType (0.6f + rnd.nextFloat() * 1.2f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (0, y + plankH - 2, w, 2);
    }

    // Vignette
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, w * 0.5f, h * 0.45f,
                                             juce::Colours::black.withAlpha (0.6f), 0, 0, true));
    g.fillRect (0, 0, w, h);

    // Logo minimal : une petite braise + le nom
    drawLogo (g, { 22.0f, 37.0f });
    g.setColour (Feu::cream);
    g.setFont (Feu::font (20.0f, true).withExtraKerningFactor (0.28f));
    g.drawText ("BRAISE", 40, 24, 200, 28, juce::Justification::centredLeft);
    g.setColour (Feu::creamDim);
    g.setFont (Feu::font (11.0f).withExtraKerningFactor (0.15f));
    g.drawText (T ("VOIX · GUITARE"), 41, 50, 200, 16, juce::Justification::centredLeft);

    // Colonnes entree / sortie
    for (auto col : { leftCol, rightCol })
    {
        auto r = col.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0, 3), 10.0f);
        g.setColour (juce::Colour (0xd0140d08));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (Feu::amber.withAlpha (0.3f));
        g.drawRoundedRectangle (r, 10.0f, 1.2f);
    }
}

void BraiseEditor::drawLogo (juce::Graphics& g, juce::Point<float> c)
{
    // halo
    g.setGradientFill (juce::ColourGradient (Feu::ember.withAlpha (0.45f), c.x, c.y,
                                             Feu::ember.withAlpha (0.0f), c.x + 11.0f, c.y, true));
    g.fillEllipse (c.x - 11.0f, c.y - 11.0f, 22.0f, 22.0f);
    // losange incandescent
    juce::Path d;
    d.addTriangle (c.x, c.y - 6.5f, c.x + 4.5f, c.y, c.x - 4.5f, c.y);
    d.addTriangle (c.x - 4.5f, c.y, c.x + 4.5f, c.y, c.x, c.y + 6.5f);
    g.setGradientFill (juce::ColourGradient (Feu::glow, c.x, c.y - 6.0f, Feu::ember, c.x, c.y + 6.0f, false));
    g.fillPath (d);
}

void BraiseEditor::paint (juce::Graphics& g)
{
    if (background.isNull()) buildBackground();
    g.drawImageAt (background, 0, 0);

    // Barre d'aide
    auto hr = helpArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (hr, 8.0f);
    g.setColour (Feu::amber);
    g.setFont (Feu::font (13.0f, true));
    g.drawText ("?", helpArea.withWidth (30), juce::Justification::centred);
    g.setColour (Feu::cream);
    g.setFont (Feu::font (13.0f));
    g.drawFittedText (helpText, helpArea.withTrimmedLeft (30).reduced (6, 0), juce::Justification::centredLeft, 1);
}

void BraiseEditor::paintOverChildren (juce::Graphics& g)
{
    // Barre de progression sous le bouton AUTO
    if (proc.autoState.load() == BraiseProcessor::autoListening)
    {
        auto bar = autoButton.getBounds().toFloat().withY ((float) autoButton.getBottom() + 3.0f).withHeight (3.0f);
        g.setColour (Feu::ledOff);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (Feu::amber);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, proc.autoProgress.load())), 1.5f);
    }

    // LED CLIP + etiquette limiteur
    auto led = clipLedArea.withWidth (16).withSizeKeepingCentre (14, 14).toFloat();
    if (clipHold > 0)
    {
        g.setColour (juce::Colour (0x66ff2a1a));
        g.fillEllipse (led.expanded (4.0f));
        g.setColour (juce::Colour (0xffff3a24));
    }
    else
        g.setColour (Feu::ledOff);
    g.fillEllipse (led);
    g.setColour (clipHold > 0 ? juce::Colour (0xffff6a50) : Feu::creamDim);
    g.setFont (Feu::font (12.0f, true));
    g.drawText ("CLIP", clipLedArea.withTrimmedLeft (22), juce::Justification::centredLeft);

    g.setColour (limitButton.getToggleState() ? Feu::cream : Feu::creamDim);
    g.drawText ("LIMITEUR", limitButton.getBounds().translated (limitButton.getWidth() + 4, 0).withWidth (70),
                juce::Justification::centredLeft);
}

//==============================================================================
void BraiseEditor::layoutRow (juce::Rectangle<int> area, std::initializer_list<ModuleCard*> row)
{
    int totalUnits = 0;
    for (auto* c : row) totalUnits += c->units;
    const int gap = 10;
    const float unitW = (float) (area.getWidth() - gap * ((int) row.size() - 1)) / (float) totalUnits;
    float x = (float) area.getX();
    for (auto* c : row)
    {
        const int w = juce::roundToInt (unitW * (float) c->units);
        c->setBounds ((int) x, area.getY(), w, area.getHeight());
        x += (float) (w + gap);
    }
}

void BraiseEditor::resized()
{
    auto r = getLocalBounds().reduced (14, 10);

    // En-tete
    auto header = r.removeFromTop (86);
    auto right = header.removeFromRight (560).withSizeKeepingCentre (560, 54);
    expertButton.setBounds (right.removeFromRight (84).withTrimmedTop (18));
    right.removeFromRight (10);
    autoButton.setBounds (right.removeFromRight (92).withTrimmedTop (18));
    right.removeFromRight (14);
    auto presetArea = right.removeFromRight (180);
    presetLabel.setBounds (presetArea.removeFromTop (18));
    presetBox.setBounds (presetArea);
    right.removeFromRight (12);
    auto srcArea = right.removeFromRight (180);
    sourceLabel.setBounds (srcArea.removeFromTop (18));
    sourceBox.setBounds (srcArea);

    r.removeFromTop (8);
    helpArea = r.removeFromBottom (32);
    r.removeFromBottom (10);

    leftCol  = r.removeFromLeft (110);
    rightCol = r.removeFromRight (110);
    r.reduce (10, 0);

    auto row1 = r.removeFromTop ((r.getHeight() - 10) / 2);
    r.removeFromTop (10);
    layoutRow (row1, { &gateCard, &hpfCard, &eqCard, &deessCard });
    layoutRow (r,    { &compCard, &warmCard, &delayCard, &revCard });

    auto placeColumn = [] (juce::Rectangle<int> col, Knob& k, LedMeter& m, juce::Rectangle<int>* extra)
    {
        auto c = col.reduced (10);
        k.label.setBounds (c.removeFromTop (20));
        k.slider.setBounds (c.removeFromTop (100));
        c.removeFromTop (8);
        if (extra != nullptr) *extra = c.removeFromBottom (56);
        m.setBounds (c.withSizeKeepingCentre (34, c.getHeight()));
    };

    juce::Rectangle<int> extra;
    placeColumn (leftCol, *inKnob, inMeter, nullptr);
    placeColumn (rightCol, *outKnob, outMeter, &extra);
    clipLedArea = extra.removeFromTop (26).reduced (8, 0);
    limitButton.setBounds (extra.removeFromTop (26).withTrimmedLeft (6).withWidth (22));

    background = {};   // reconstruit au prochain paint
}
