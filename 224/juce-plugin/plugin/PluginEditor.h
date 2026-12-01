// The plugin's editor. My_Adaptions: it opens on the hardware-style panel
// (editor/hardware_panel.hpp, 800 x 480, scaled); its SETUP button shows the
// full EditorView (editor/editor_view.hpp: ROM sets, outputs, every page),
// whose PANEL button goes back. Both are fed by the processor's UiSnapshot and
// send the processor's UiCommands. Resizable.
#pragma once
#include "../editor/editor_view.hpp"
#include "../editor/hardware_panel.hpp"
#include <juce_audio_processors/juce_audio_processors.h>

class PluginProcessor;

class PluginEditor final : public juce::AudioProcessorEditor {
public:
    explicit PluginEditor(PluginProcessor &processor);
    ~PluginEditor() override;

    void resized() override;

private:
    void showPanel(bool panel);

    lexui::HardwarePanel panel_;
    lexui::EditorView view_;
    juce::TextButton back_{"PANEL"};
    bool showingPanel_ = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
