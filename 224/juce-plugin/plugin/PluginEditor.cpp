#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "embedded.hpp"

PluginEditor::PluginEditor(PluginProcessor &processor)
    : AudioProcessorEditor(processor),
      panel_(lexplug::embeddedCatalogs(), [&processor](lexui::UiSnapshot &s) { processor.readUiSnapshot(s); },
             processor.uiCommands()),
      view_(lexplug::embeddedCatalogs(), lexplug::embeddedHelp(),
            [&processor](lexui::UiSnapshot &s) { processor.readUiSnapshot(s); }, processor.uiCommands()) {
    addChildComponent(panel_);
    addChildComponent(view_);
    addChildComponent(back_);
    panel_.onSetup = [this] { showPanel(false); };
    back_.onClick = [this] { showPanel(true); };
    setResizable(true, true);
    setResizeLimits(400, 240, 2400, 2000);
    setSize(lexui::HardwarePanel::kWidth, lexui::HardwarePanel::kHeight);
    showPanel(true);
}

PluginEditor::~PluginEditor() = default;

void PluginEditor::showPanel(bool panel) {
    showingPanel_ = panel;
    panel_.setVisible(panel);
    view_.setVisible(!panel);
    back_.setVisible(!panel);
    back_.toFront(false);
    resized();
}

void PluginEditor::resized() {
    panel_.setBounds(getLocalBounds());
    view_.setBounds(getLocalBounds());
    back_.setBounds(getWidth() - 84, 6, 72, 24);
}
