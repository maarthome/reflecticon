// My_Adaptions: a hardware-style front panel for the 224 plugin's editor (the
// X11 GUI on the Raspberry Pi / Zynthian), next to the skeletal EditorView.
//
// It draws the control head of the firmware that runs, from the catalog's
// remote:
//   Panel224  the original 224: PROGRAM 1-6 load the factory programs,
//             PROGRAM 7 / 8 are MODE ENH / DECAY OPT (LEDs), SHIFT shows the
//             second page (DIFFUSION).
//   Panel     the 224X v8.1: PROGRAM 1-8 pick the variation, CALL opens the
//             program list, IMED steps the pages.
//   Larc      the 224XL's LARC: PROG / BANK step the programs, VAR 1-8, PAGE.
// Six faders follow the current page's six slots; INPUT and MIX are the
// plugin's level and dry/wet. The red display shows the program, then the
// parameter last touched. Clicking the display opens the program list.
//
// Like EditorView it never touches the machine: it reads the UiSnapshot and
// sends UiCommands. Designed at 800 x 480 (the 7" DSI display) and scaled to
// the editor's size.
#pragma once
#include "ui_interface.hpp"
#include "../source/catalog/catalog.hpp"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <string>
#include <vector>

namespace lexui {

class HardwarePanel : public juce::Component, private juce::Timer {
public:
    using SnapshotReader = std::function<void(UiSnapshot &)>;

    static constexpr int kWidth = 800;
    static constexpr int kHeight = 480;

    HardwarePanel(const lexcat::CatalogLibrary &catalogs, SnapshotReader read, UiCommands &commands);
    ~HardwarePanel() override;

    // Read the snapshot now and redraw (the timer does this at 20 Hz).
    void refresh() { timerCallback(); }

    // Called when the SETUP button is pressed (the owner shows the full editor).
    std::function<void()> onSetup;

    void paint(juce::Graphics &g) override;
    void mouseDown(const juce::MouseEvent &e) override;
    void mouseDrag(const juce::MouseEvent &e) override;
    void mouseUp(const juce::MouseEvent &e) override;

private:
    void timerCallback() override;

    enum class Hit { None, Display, Setup, Button, Fader };
    struct Button {
        juce::Rectangle<float> area;
        juce::String label;
        bool led = false;          // has an LED
        bool lit = false;
        bool enabled = true;
        std::function<void()> press;
    };
    struct Fader {
        juce::Rectangle<float> track;   // the slot the cap runs in
        juce::String name;
        juce::String value;
        float position = 0.0f;          // 0 bottom .. 1 top
        bool active = false;
        int k = 0;                      // slider_k (1..36), 0 = none; -1 INPUT, -2 MIX
        double holdUntil = 0.0;         // the user's move is on its way
    };

    void rebuild();                     // buttons and faders for the snapshot
    void layoutFaders();
    const lexcat::Program *program() const;
    int pageCount() const;
    void openProgramMenu();
    void stepProgram(int delta);
    void setFaderFromY(Fader &fader, float y);
    juce::Point<float> toDesign(juce::Point<float> p) const;
    void focus(const juce::String &name, const juce::String &value);

    const lexcat::CatalogLibrary &catalogs_;
    SnapshotReader read_;
    UiCommands &commands_;

    UiSnapshot snap_{};
    const lexcat::Catalog *catalog_ = nullptr;
    int programIndex_ = -1;
    int page_ = 0;                      // index into Program::pages
    juce::String model_;
    juce::StringArray legend_;          // printed beside the display
    juce::String line1_, line2_;
    juce::String focusName_, focusValue_;
    double focusUntil_ = 0.0;

    std::vector<Button> buttons_;
    std::vector<Fader> faders_;
    juce::Rectangle<float> display_, setup_;
    Hit hit_ = Hit::None;
    int hitIndex_ = -1;
};

}  // namespace lexui
