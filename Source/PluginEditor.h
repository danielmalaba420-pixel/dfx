// DFX by Danova — interface Obsidienne : la facade vient du rendu 3D, le code dessine ce qui bouge.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

class DFXEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DFXEditor (DFXProcessor&);
    ~DFXEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override {}
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;

    static constexpr int kW = 1000, kH = 640;

private:
    void timerCallback() override;
    juce::Font font (int which, float size) const;      // 0 semibold, 1 medium, 2 bold, 3 display

    void drawCategories (juce::Graphics&);
    void drawScreen (juce::Graphics&);
    void drawWaveform (juce::Graphics&, juce::Rectangle<float>);
    void drawKnobs (juce::Graphics&);
    void drawLengths (juce::Graphics&);
    void drawButtons (juce::Graphics&);
    void drawSpaced (juce::Graphics&, const juce::String&, float x, float y, juce::Justification, float spacing);

    std::vector<int> visibleItems() const;
    int knobAt (juce::Point<float>) const;
    juce::RangedAudioParameter* knobParam (int k) const;

    DFXProcessor& proc;
    juce::Image skin;
    juce::Typeface::Ptr faces[4];
    int lastUi = -1;
    int listScroll = 0;
    int dragKnob = -1; float dragStartValue = 0; float dragStartY = 0;
    bool draggingFile = false;
    int hoverRow = -1;

    // zones (coordonnees de l'interface, 1000 x 640)
    const juce::Rectangle<float> screenR { 240, 96, 724, 312 };
    const juce::Rectangle<float> listR { 254, 142, 182, 240 };
    const juce::Rectangle<float> waveR { 465, 150, 475, 170 };
    const juce::Rectangle<float> dragR { 750, 356, 192, 38 };
    const juce::Rectangle<float> playR { 710, 502, 116, 48 };
    const juce::Rectangle<float> favR { 839, 502, 116, 48 };
    const juce::Rectangle<float> syncR { 35, 511, 180, 35 };
    static constexpr int kRows = 10;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DFXEditor)
};
