// My_Adaptions: see hardware_panel.hpp.
#include "hardware_panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace lexui {

namespace {

constexpr float kW = float(HardwarePanel::kWidth);
constexpr float kH = float(HardwarePanel::kHeight);
constexpr double kHoldSeconds = 0.6;    // a moved fader ignores the snapshot this long
constexpr double kFocusSeconds = 2.5;   // the display shows the touched parameter this long
constexpr float kLevelMin = -24.0f, kLevelMax = 30.0f;

const juce::Colour kLed(0xffff3b2f);
const juce::Colour kLedDim(0xff3a0d0a);
const juce::Colour kGlass(0xff140404);
const juce::Colour kPlateTop(0xff2c3036);
const juce::Colour kPlateBottom(0xff17191d);
const juce::Colour kButton(0xff3b4048);
const juce::Colour kButtonText(0xffdfe3e8);
const juce::Colour kPrint(0xffc9ced6);   // the panel's printed legends

std::string cString(const char *text, size_t capacity) {
    return std::string(text, strnlen(text, capacity));
}

double now() {
    return juce::Time::getMillisecondCounterHiRes() / 1000.0;
}

juce::Font font(float height, bool bold = false) {
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font ledFont(float height) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, juce::Font::bold));
}

uint8_t toggleBit(const juce::String &label) {
    if (label == "DYN DECAY") return kToggleDynDecay;
    if (label == "MODE ENH") return kToggleModeEnh;
    if (label == "DECAY OPT") return kToggleDecayOpt;
    if (label == "MUTE") return kToggleMute;
    return 0;
}

// `count` boxes of width w in a row from x, `gap` apart.
juce::Rectangle<float> cell(float x, float y, float w, float h, float gap, int i) {
    return {x + float(i) * (w + gap), y, w, h};
}

}  // namespace

HardwarePanel::HardwarePanel(const lexcat::CatalogLibrary &catalogs, SnapshotReader read, UiCommands &commands)
    : catalogs_(catalogs), read_(std::move(read)), commands_(commands) {
    snap_ = defaultSnapshot();
    display_ = {20.0f, 48.0f, 470.0f, 84.0f};
    setup_ = {706.0f, 10.0f, 74.0f, 26.0f};
    faders_.resize(8);
    faders_[6].k = -1;
    faders_[6].name = "INPUT";
    faders_[7].k = -2;
    faders_[7].name = "MIX";
    layoutFaders();
    rebuild();
    setOpaque(true);
    startTimerHz(20);
}

HardwarePanel::~HardwarePanel() {
    stopTimer();
}

// ---------------------------------------------------------------------
// Snapshot -> panel
// ---------------------------------------------------------------------

const lexcat::Program *HardwarePanel::program() const {
    if (catalog_ == nullptr || programIndex_ < 0 || size_t(programIndex_) >= catalog_->programs.size()) {
        return nullptr;
    }
    return &catalog_->programs[size_t(programIndex_)];
}

int HardwarePanel::pageCount() const {
    const lexcat::Program *p = program();
    return p == nullptr ? 0 : int(p->pages.size());
}

void HardwarePanel::layoutFaders() {
    // Six parameter faders, then INPUT and MIX after a gap.
    for (int i = 0; i < 8; i++) {
        float x = i < 6 ? 22.0f + float(i) * 98.0f : 628.0f + float(i - 6) * 82.0f;
        float w = i < 6 ? 92.0f : 76.0f;
        faders_[size_t(i)].track = {x + w / 2.0f - 4.0f, 232.0f, 8.0f, 200.0f};
    }
}

void HardwarePanel::rebuild() {
    buttons_.clear();
    legend_.clear();
    const bool ready = catalog_ != nullptr && snap_.status != UiStatus::MissingRoms &&
                       snap_.status != UiStatus::Booting && snap_.status != UiStatus::MachineStopped;
    const lexcat::Program *p = program();
    auto add = [this, ready](juce::Rectangle<float> area, juce::String label, bool led, bool lit, bool enabled,
                             std::function<void()> press) {
        buttons_.push_back({area, std::move(label), led, lit, enabled && ready, std::move(press)});
    };
    auto hasVariation = [p](int v) {
        return p != nullptr && std::find(p->variations.begin(), p->variations.end(), v) != p->variations.end();
    };
    const float rowY = 146.0f, rowH = 38.0f;

    if (catalog_ == nullptr) {
        model_ = "224";
        return;
    }
    switch (catalog_->remote) {
        case lexcat::Remote::Panel224: {
            model_ = "224 DIGITAL REVERBERATOR";
            legend_ = juce::StringArray{"PROGRAM 1-6  FACTORY PROGRAMS", "PROGRAM 7  MODE ENHANCEMENT",
                                        "PROGRAM 8  DECAY OPTIMIZATION", "SHIFT  DIFFUSION PAGE"};
            for (int n = 1; n <= 8; n++) {
                auto area = cell(22.0f, rowY, 62.0f, rowH, 8.0f, n - 1);
                if (n <= 6) {
                    int index = -1;
                    juce::String want = "PROG " + juce::String(n);
                    for (size_t i = 0; i < catalog_->programs.size(); i++) {
                        if (juce::String(catalog_->programs[i].buttons) == want) {
                            index = int(i);
                        }
                    }
                    add(area, juce::String(n), true, index >= 0 && index == programIndex_, index >= 0,
                        [this, index] { commands_.selectProgram(index); });
                } else {
                    juce::String label = n == 7 ? "MODE ENH" : "DECAY OPT";
                    uint8_t bit = toggleBit(label);
                    bool on = (snap_.toggles & bit) != 0;
                    add(area, juce::String(n), true, on, (snap_.togglesKnown & bit) != 0,
                        [this, label, on] { commands_.setToggle(label.toStdString(), !on); });
                }
            }
            add(cell(600.0f, rowY, 80.0f, rowH, 0.0f, 0), "SHIFT", true, page_ == 1, pageCount() > 1,
                [this] { page_ = page_ == 1 ? 0 : 1; rebuild(); });
            break;
        }
        case lexcat::Remote::Panel: {
            model_ = "224X";
            legend_ = juce::StringArray{"CALL  PROGRAM LIST", "PROGRAM 1-8  VARIATION", "IMED  NEXT PAGE",
                                        "TOUCH THE DISPLAY  PROGRAMS"};
            add(cell(22.0f, rowY, 62.0f, rowH, 8.0f, 0), "CALL", false, false, true, [this] { openProgramMenu(); });
            for (int n = 1; n <= 8; n++) {
                add(cell(92.0f, rowY, 52.0f, rowH, 6.0f, n - 1), juce::String(n), true, snap_.variation == n && p != nullptr,
                    hasVariation(n), [this, n] { commands_.selectVariation(n); });
            }
            add(cell(570.0f, rowY, 70.0f, rowH, 0.0f, 0), "IMED", false, false, pageCount() > 1,
                [this] { page_ = (page_ + 1) % std::max(1, pageCount()); rebuild(); });
            break;
        }
        case lexcat::Remote::Larc: {
            model_ = "224XL  LARC";
            add(cell(22.0f, rowY, 46.0f, rowH, 4.0f, 0), "BANK-", false, false, true, [this] { stepProgram(-100); });
            add(cell(22.0f, rowY, 46.0f, rowH, 4.0f, 1), "BANK+", false, false, true, [this] { stepProgram(100); });
            add(cell(22.0f, rowY, 46.0f, rowH, 4.0f, 2), "PROG-", false, false, true, [this] { stepProgram(-1); });
            add(cell(22.0f, rowY, 46.0f, rowH, 4.0f, 3), "PROG+", false, false, true, [this] { stepProgram(1); });
            for (int n = 1; n <= 8; n++) {
                add(cell(232.0f, rowY, 40.0f, rowH, 4.0f, n - 1), "V" + juce::String(n), true,
                    snap_.variation == n && p != nullptr, hasVariation(n), [this, n] { commands_.selectVariation(n); });
            }
            // The toggles (and MUTE) to the right of the display.
            std::vector<lexcat::Toggle> toggles = catalog_->toggles();
            if (catalog_->hasMute()) {
                toggles.push_back(lexcat::Catalog::muteToggle());
            }
            for (size_t i = 0; i < toggles.size() && i < 4; i++) {
                juce::String label(toggles[i].label);
                uint8_t bit = toggleBit(label);
                bool on = (snap_.toggles & bit) != 0;
                add(cell(504.0f + float(i % 2) * 142.0f, 48.0f + float(i / 2) * 44.0f, 134.0f, 38.0f, 0.0f, 0), label, true,
                    on, (snap_.togglesKnown & bit) != 0 || bit == kToggleMute,
                    [this, label, on] { commands_.setToggle(label.toStdString(), !on); });
            }
            break;
        }
    }
    // PAGE stepping, for the remotes that do not page with SHIFT / IMED.
    if (catalog_->remote == lexcat::Remote::Larc) {
        add(cell(600.0f, rowY, 86.0f, rowH, 4.0f, 0), "PAGE-", false, false, pageCount() > 1,
            [this] { page_ = (page_ + pageCount() - 1) % std::max(1, pageCount()); rebuild(); });
        add(cell(600.0f, rowY, 86.0f, rowH, 4.0f, 1), "PAGE+", false, false, pageCount() > 1,
            [this] { page_ = (page_ + 1) % std::max(1, pageCount()); rebuild(); });
    } else if (catalog_->remote == lexcat::Remote::Panel224) {
        add(cell(690.0f, rowY, 90.0f, rowH, 0.0f, 0), "PROGRAMS", false, false, true, [this] { openProgramMenu(); });
    } else {
        add(cell(650.0f, rowY, 130.0f, rowH, 0.0f, 0), "PROGRAMS", false, false, true, [this] { openProgramMenu(); });
    }

    // The six faders: the current page's slots.
    for (int i = 0; i < 6; i++) {
        Fader &f = faders_[size_t(i)];
        f.k = 0;
        f.active = false;
        f.name.clear();
        f.value.clear();
    }
    if (p != nullptr && page_ >= 0 && page_ < pageCount()) {
        const lexcat::Page &page = p->pages[size_t(page_)];
        for (size_t slot = 0; slot < page.sliders.size() && slot < 6; slot++) {
            const lexcat::Slider &slider = page.sliders[slot];
            if (!slider.named()) {
                continue;
            }
            Fader &f = faders_[slot];
            f.k = p->genericIndexOf(page.page, int(slot));
            f.name = juce::String(slider.name).trim();
            f.active = f.k >= 1 && f.k <= kSliders;
        }
    }
}

void HardwarePanel::timerCallback() {
    UiSnapshot s{};
    read_(s);
    const lexcat::Catalog *catalog = catalogs_.find(cString(s.romHash, sizeof s.romHash));
    bool changed = catalog != catalog_ || s.program != snap_.program || s.variation != snap_.variation ||
                   s.toggles != snap_.toggles || s.togglesKnown != snap_.togglesKnown || s.status != snap_.status;
    if (catalog != catalog_ || s.program != snap_.program) {
        page_ = 0;
    }
    snap_ = s;
    catalog_ = catalog;
    programIndex_ = catalog_ != nullptr ? s.program : -1;
    if (changed) {
        rebuild();
    }

    // Faders from the snapshot (unless the user's move is on its way).
    const double t = now();
    const lexcat::Program *p = program();
    for (int i = 0; i < 6; i++) {
        Fader &f = faders_[size_t(i)];
        if (!f.active || p == nullptr || catalog_ == nullptr || t < f.holdUntil) {
            continue;
        }
        const lexcat::Slider &slider = p->slider(p->generic[size_t(f.k - 1)]);
        std::string text = cString(s.sliderText[f.k - 1], kTextLength);
        int stored = s.stored[f.k - 1];
        int position = lexcat::sliderPosition(slider, stored, text, catalog_->rawMax());
        if (text.empty()) {
            text = lexcat::tableText(slider.table, stored);
        }
        f.value = juce::String(text).trim();
        float span = float(std::max(1, catalog_->rawMax() - catalog_->rawMin()));
        f.position = juce::jlimit(0.0f, 1.0f, float(position - catalog_->rawMin()) / span);
    }
    if (t >= faders_[6].holdUntil) {
        faders_[6].position = (s.levelDb - kLevelMin) / (kLevelMax - kLevelMin);
    }
    faders_[6].value = (s.levelDb > 0.05f ? "+" : "") + juce::String(s.levelDb, 1) + " dB";
    faders_[6].active = true;
    if (t >= faders_[7].holdUntil) {
        faders_[7].position = s.dryWet;
    }
    faders_[7].value = juce::String(std::lround(s.dryWet * 100.0f)) + " %";
    faders_[7].active = true;

    // The display.
    juce::String l1, l2;
    switch (s.status) {
        case UiStatus::MissingRoms: l1 = "NO ROMS"; l2 = "PRESS SETUP"; break;
        case UiStatus::Booting: l1 = "BOOTING"; break;
        case UiStatus::MachineStopped: l1 = "STOPPED"; l2 = juce::String(cString(s.statusText, sizeof s.statusText)).toUpperCase(); break;
        default: break;
    }
    if (l1.isEmpty()) {
        if (p != nullptr) {
            l1 = juce::String(p->where) + " " + juce::String(p->name);
            if (p->variations.size() > 1) {
                l1 << " V" << s.variation;
            }
        } else {
            l1 = "----";
        }
        if (t < focusUntil_) {
            l2 = focusName_ + "  " + focusValue_;
        } else if (s.status == UiStatus::LoadingProgram) {
            l2 = "LOADING";
        } else if (p != nullptr && pageCount() > 0) {
            const lexcat::Page &page = p->pages[size_t(page_)];
            l2 = "PAGE " + juce::String(page.page) + "/" + juce::String(pageCount());
            if (!page.heading.empty()) {
                l2 << "  " << juce::String(page.heading).trim();
            }
        }
    }
    line1_ = l1.toUpperCase();
    line2_ = l2.toUpperCase();
    repaint();
}

// ---------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------

void HardwarePanel::focus(const juce::String &name, const juce::String &value) {
    focusName_ = name;
    focusValue_ = value;
    focusUntil_ = now() + kFocusSeconds;
}

void HardwarePanel::openProgramMenu() {
    if (catalog_ == nullptr) {
        return;
    }
    juce::PopupMenu menu;
    juce::String group;
    juce::PopupMenu sub;
    for (size_t i = 0; i < catalog_->programs.size(); i++) {
        const lexcat::Program &p = catalog_->programs[i];
        juce::String g(p.group);
        if (g != group && sub.getNumItems() > 0) {
            menu.addSubMenu(group.isEmpty() ? juce::String("PROGRAMS") : group, sub);
            sub = juce::PopupMenu();
        }
        group = g;
        sub.addItem(int(i) + 1, juce::String(p.label), true, int(i) == programIndex_);
    }
    if (sub.getNumItems() > 0) {
        if (menu.getNumItems() == 0) {
            menu = sub;
        } else {
            menu.addSubMenu(group.isEmpty() ? juce::String("PROGRAMS") : group, sub);
        }
    }
    juce::Component::SafePointer<HardwarePanel> self(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int result) {
        if (self != nullptr && result > 0) {
            self->commands_.selectProgram(result - 1);
        }
    });
}

void HardwarePanel::stepProgram(int delta) {
    if (catalog_ == nullptr || catalog_->programs.empty()) {
        return;
    }
    int count = int(catalog_->programs.size());
    int current = std::max(0, programIndex_);
    int next = current;
    if (delta == 1 || delta == -1) {
        next = (current + delta + count) % count;
    } else {
        // A bank step: the first program of the next / previous bank.
        int bank = catalog_->programs[size_t(current)].bank;
        int step = delta > 0 ? 1 : -1;
        int i = current;
        for (int n = 0; n < count; n++) {
            i = (i + step + count) % count;
            if (catalog_->programs[size_t(i)].bank != bank) {
                break;
            }
        }
        int target = catalog_->programs[size_t(i)].bank;
        while (i > 0 && catalog_->programs[size_t(i - 1)].bank == target) {
            i--;
        }
        next = i;
    }
    commands_.selectProgram(next);
}

void HardwarePanel::setFaderFromY(Fader &f, float y) {
    float pos = juce::jlimit(0.0f, 1.0f, (f.track.getBottom() - y) / f.track.getHeight());
    f.position = pos;
    f.holdUntil = now() + kHoldSeconds;
    if (f.k == -1) {
        float db = std::round((kLevelMin + pos * (kLevelMax - kLevelMin)) * 2.0f) / 2.0f;
        commands_.setLevelDb(db);
        f.value = (db > 0.05f ? "+" : "") + juce::String(db, 1) + " dB";
    } else if (f.k == -2) {
        commands_.setDryWet(pos);
        f.value = juce::String(std::lround(pos * 100.0f)) + " %";
    } else if (f.k >= 1 && catalog_ != nullptr) {
        const lexcat::Program *p = program();
        int raw = catalog_->rawMin() + int(std::lround(pos * float(catalog_->rawMax() - catalog_->rawMin())));
        commands_.moveSlider(f.k, raw);
        if (p != nullptr) {
            f.value = juce::String(lexcat::tableText(p->slider(p->generic[size_t(f.k - 1)]).table, raw)).trim();
        }
    }
    focus(f.name, f.value);
    repaint();
}

// ---------------------------------------------------------------------
// Mouse (in design coordinates)
// ---------------------------------------------------------------------

juce::Point<float> HardwarePanel::toDesign(juce::Point<float> p) const {
    float s = std::min(float(getWidth()) / kW, float(getHeight()) / kH);
    float ox = (float(getWidth()) - kW * s) / 2.0f, oy = (float(getHeight()) - kH * s) / 2.0f;
    return {(p.x - ox) / s, (p.y - oy) / s};
}

void HardwarePanel::mouseDown(const juce::MouseEvent &e) {
    auto p = toDesign(e.position);
    hit_ = Hit::None;
    hitIndex_ = -1;
    if (setup_.contains(p)) {
        hit_ = Hit::Setup;
        return;
    }
    if (display_.contains(p)) {
        openProgramMenu();
        return;
    }
    for (size_t i = 0; i < buttons_.size(); i++) {
        if (buttons_[i].area.contains(p)) {
            hit_ = Hit::Button;
            hitIndex_ = int(i);
            repaint();
            return;
        }
    }
    for (size_t i = 0; i < faders_.size(); i++) {
        Fader &f = faders_[i];
        if (f.active && f.track.expanded(40.0f, 14.0f).contains(p)) {
            hit_ = Hit::Fader;
            hitIndex_ = int(i);
            UiGesture which = f.k == -1 ? UiGesture::Level : f.k == -2 ? UiGesture::DryWet : UiGesture::Slider;
            commands_.gesture(which, std::max(0, f.k), true);
            setFaderFromY(f, p.y);
            return;
        }
    }
}

void HardwarePanel::mouseDrag(const juce::MouseEvent &e) {
    if (hit_ == Hit::Fader && hitIndex_ >= 0) {
        setFaderFromY(faders_[size_t(hitIndex_)], toDesign(e.position).y);
    }
}

void HardwarePanel::mouseUp(const juce::MouseEvent &e) {
    auto p = toDesign(e.position);
    if (hit_ == Hit::Setup && setup_.contains(p)) {
        if (onSetup) {
            onSetup();
        }
    } else if (hit_ == Hit::Button && hitIndex_ >= 0 && size_t(hitIndex_) < buttons_.size()) {
        Button &b = buttons_[size_t(hitIndex_)];
        if (b.enabled && b.area.contains(p) && b.press) {
            auto press = b.press;   // press() may rebuild buttons_
            press();
        }
    } else if (hit_ == Hit::Fader && hitIndex_ >= 0) {
        Fader &f = faders_[size_t(hitIndex_)];
        UiGesture which = f.k == -1 ? UiGesture::Level : f.k == -2 ? UiGesture::DryWet : UiGesture::Slider;
        commands_.gesture(which, std::max(0, f.k), false);
    }
    hit_ = Hit::None;
    hitIndex_ = -1;
    repaint();
}

// ---------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------

void HardwarePanel::paint(juce::Graphics &g) {
    g.fillAll(juce::Colours::black);
    float s = std::min(float(getWidth()) / kW, float(getHeight()) / kH);
    float ox = (float(getWidth()) - kW * s) / 2.0f, oy = (float(getHeight()) - kH * s) / 2.0f;
    g.addTransform(juce::AffineTransform::scale(s).translated(ox, oy));

    // The plate.
    juce::Rectangle<float> plate(0.0f, 0.0f, kW, kH);
    g.setGradientFill(juce::ColourGradient(kPlateTop, 0.0f, 0.0f, kPlateBottom, 0.0f, kH, false));
    g.fillRect(plate);
    g.setColour(juce::Colours::white.withAlpha(0.03f));
    for (float y = 2.0f; y < kH; y += 3.0f) {
        g.drawHorizontalLine(int(y), 0.0f, kW);
    }
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawRect(plate, 2.0f);

    // Legends.
    g.setColour(juce::Colours::white);
    g.setFont(font(24.0f, true));
    g.drawText("LEXICON", juce::Rectangle<float>(20.0f, 8.0f, 160.0f, 30.0f), juce::Justification::centredLeft);
    g.setColour(kPrint);
    g.setFont(font(13.0f, false));
    g.drawText(model_, juce::Rectangle<float>(160.0f, 12.0f, 420.0f, 24.0f), juce::Justification::centredLeft);

    // SETUP.
    bool setupDown = hit_ == Hit::Setup;
    g.setColour(setupDown ? kButton.brighter(0.3f) : kButton);
    g.fillRoundedRectangle(setup_, 4.0f);
    g.setColour(kButtonText);
    g.setFont(font(12.0f, true));
    g.drawText("SETUP", setup_, juce::Justification::centred);

    // The display window.
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(display_.expanded(3.0f), 5.0f);
    g.setColour(kGlass);
    g.fillRoundedRectangle(display_, 4.0f);
    auto drawLed = [&g](const juce::String &text, juce::Rectangle<float> area, float height) {
        g.setFont(ledFont(height));
        g.setColour(kLed.withAlpha(0.25f));
        g.drawText(text, area.translated(0.0f, 1.0f).expanded(1.0f, 0.0f), juce::Justification::centredLeft, true);
        g.setColour(kLed);
        g.drawText(text, area, juce::Justification::centredLeft, true);
    };
    drawLed(line1_, display_.reduced(14.0f, 8.0f).removeFromTop(36.0f), 24.0f);
    drawLed(line2_, display_.reduced(14.0f, 8.0f).removeFromBottom(30.0f), 19.0f);

    // The printed legend beside the display.
    g.setColour(kPrint.withAlpha(0.8f));
    g.setFont(font(11.0f, true));
    for (int i = 0; i < legend_.size(); i++) {
        g.drawText(legend_[i], juce::Rectangle<float>(508.0f, 52.0f + float(i) * 20.0f, 272.0f, 18.0f),
                   juce::Justification::centredLeft, true);
    }

    // Buttons.
    for (size_t i = 0; i < buttons_.size(); i++) {
        const Button &b = buttons_[i];
        bool down = hit_ == Hit::Button && hitIndex_ == int(i);
        float alpha = b.enabled ? 1.0f : 0.35f;
        auto area = b.area;
        g.setColour(juce::Colours::black.withAlpha(0.7f * alpha));
        g.fillRoundedRectangle(area.translated(0.0f, 2.0f), 4.0f);
        g.setGradientFill(juce::ColourGradient((down ? kButton.brighter(0.35f) : kButton.brighter(0.12f)).withMultipliedAlpha(alpha),
                                               0.0f, area.getY(), kButton.darker(0.3f).withMultipliedAlpha(alpha), 0.0f,
                                               area.getBottom(), false));
        g.fillRoundedRectangle(area, 4.0f);
        if (b.led) {
            auto led = juce::Rectangle<float>(area.getX() + 6.0f, area.getY() + 6.0f, 7.0f, 7.0f);
            g.setColour(b.lit ? kLed : kLedDim);
            g.fillEllipse(led);
            if (b.lit) {
                g.setColour(kLed.withAlpha(0.3f));
                g.fillEllipse(led.expanded(3.0f));
            }
        }
        g.setColour(kButtonText.withAlpha(alpha));
        g.setFont(font(b.label.length() > 6 ? 11.0f : 14.0f, true));
        g.drawText(b.label, area.withTrimmedLeft(b.led ? 8.0f : 0.0f), juce::Justification::centred, true);
    }

    // Faders.
    g.setColour(kPrint.withAlpha(0.4f));
    g.drawVerticalLine(612, 200.0f, 470.0f);
    for (const Fader &f : faders_) {
        auto column = juce::Rectangle<float>(f.track.getCentreX() - 46.0f, 196.0f, 92.0f, 280.0f);
        float alpha = f.active ? 1.0f : 0.3f;
        g.setColour(kPrint.withAlpha(alpha));
        g.setFont(font(f.name.length() > 11 ? 10.0f : 12.0f, true));
        g.drawFittedText(f.active ? f.name : juce::String("--"), column.withHeight(24.0f).toNearestInt(),
                         juce::Justification::centred, 2, 0.7f);
        // Scale ticks.
        g.setColour(kPrint.withAlpha(0.35f * alpha));
        for (int t = 0; t <= 10; t++) {
            float y = f.track.getBottom() - f.track.getHeight() * float(t) / 10.0f;
            float len = t % 5 == 0 ? 12.0f : 7.0f;
            g.drawHorizontalLine(int(y), f.track.getX() - 6.0f - len, f.track.getX() - 6.0f);
            g.drawHorizontalLine(int(y), f.track.getRight() + 6.0f, f.track.getRight() + 6.0f + len);
        }
        // The slot.
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(f.track, 3.0f);
        // The cap.
        if (f.active) {
            float y = f.track.getBottom() - f.track.getHeight() * f.position;
            auto cap = juce::Rectangle<float>(f.track.getCentreX() - 20.0f, y - 11.0f, 40.0f, 22.0f);
            g.setColour(juce::Colours::black.withAlpha(0.5f));
            g.fillRoundedRectangle(cap.translated(0.0f, 3.0f), 3.0f);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe8eaed), 0.0f, cap.getY(), juce::Colour(0xff9aa0a8), 0.0f,
                                                   cap.getBottom(), false));
            g.fillRoundedRectangle(cap, 3.0f);
            g.setColour(juce::Colours::black);
            g.drawHorizontalLine(int(cap.getCentreY()), cap.getX() + 3.0f, cap.getRight() - 3.0f);
        }
        // The value.
        g.setColour(f.active ? kLed : kLedDim);
        g.setFont(ledFont(12.0f));
        g.drawFittedText(f.active ? f.value : juce::String(), juce::Rectangle<int>(int(column.getX()), 444, 92, 24),
                         juce::Justification::centred, 1, 0.6f);
    }
}

}  // namespace lexui
