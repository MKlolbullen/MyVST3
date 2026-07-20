#include "PluginEditor.h"

MyVST3Editor::MyVST3Editor (MyVST3Processor& p)
    : AudioProcessorEditor (p),
      proc (p)
{
    setLookAndFeel (&lookAndFeel);

    titleLabel.setText ("MyVST3", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, theme::text);
    addAndMakeVisible (titleLabel);

    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, ParamIDs::bypass, bypassButton);

    eqView     = new EqView (proc);
    compView   = new CompressorView (proc);
    auto* revView = new ReverbView (proc);
    masterView = new MasterView (proc);
    auto* genView = new GenView();
    auto* tracksView = new TracksView();
    auto* libraryView = new LibraryView();
    auto* sampleView = new SampleView (proc);
    auto* tapView = new TapView (proc);

    tabs.addTab ("EQ",       theme::panel, eqView,      true);
    tabs.addTab ("Comp",     theme::panel, compView,    true);
    tabs.addTab ("Reverb",   theme::panel, revView,     true);
    tabs.addTab ("Master",   theme::panel, masterView,  true);
    tabs.addTab ("Generate", theme::panel, genView,     true);
    tabs.addTab ("Tracks",   theme::panel, tracksView,  true);
    tabs.addTab ("Tap",      theme::panel, tapView,     true);
    tabs.addTab ("Library",  theme::panel, libraryView, true);
    tabs.addTab ("Sample",   theme::panel, sampleView,  true);
    tabs.setTabBarDepth (30);
    tabs.setOutline (0);
    addAndMakeVisible (tabs);

    setResizable (true, true);
    setResizeLimits (680, 460, 1400, 900);
    setSize (760, 520);

    startTimerHz (30);
}

MyVST3Editor::~MyVST3Editor()
{
    setLookAndFeel (nullptr);
}

void MyVST3Editor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    g.setColour (theme::header);
    g.fillRect (getLocalBounds().removeFromTop (38));
}

void MyVST3Editor::resized()
{
    auto area = getLocalBounds();
    auto headerArea = area.removeFromTop (38);
    titleLabel.setBounds (headerArea.removeFromLeft (160).reduced (12, 4));
    bypassButton.setBounds (headerArea.removeFromRight (90).reduced (4, 7));

    tabs.setBounds (area);
}

void MyVST3Editor::timerCallback()
{
    eqView->update();
    compView->update();
    masterView->update();
}
