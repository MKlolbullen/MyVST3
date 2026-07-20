#pragma once

#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/Views.h"
#include "ui/GenView.h"
#include "ui/TracksView.h"
#include "ui/LibraryView.h"
#include "ui/SampleView.h"
#include "ui/TapView.h"

class MyVST3Editor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit MyVST3Editor (MyVST3Processor& processor);
    ~MyVST3Editor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    MyVST3Processor& proc;
    StripLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    juce::ToggleButton bypassButton { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };

    // Owned by `tabs`; kept for the timer updates.
    EqView* eqView = nullptr;
    CompressorView* compView = nullptr;
    MasterView* masterView = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyVST3Editor)
};
