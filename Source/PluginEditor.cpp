#include "PluginEditor.h"
using namespace juce;
namespace
{
const Colour cyan(0xff00dcf6), silver(0xffd7e3ed), black(0xff050a0f);
Font font(float size, bool bold = true)
{
    return Font(FontOptions("Helvetica Neue", size, bold ? Font::bold : Font::plain));
}
void text(Graphics &g, const String &s, Rectangle<float> r, float size, Colour colour = silver,
          Justification align = Justification::centred)
{
    g.setColour(Colour(0xff000000));
    g.setFont(font(size));
    g.drawText(s, r.translated(0, 1.5f), align);
    g.setColour(colour);
    g.drawText(s, r, align);
}
void screw(Graphics &g, float x, float y)
{
    g.setGradientFill(
        ColourGradient(Colour(0xff9bafba), x - 6, y - 6, Colour(0xff0b1015), x + 6, y + 7, false));
    g.fillEllipse(x - 9, y - 9, 18, 18);
    g.setColour(black);
    g.fillEllipse(x - 6, y - 6, 12, 12);
    g.setColour(Colour(0xff536575));
    g.drawLine(x - 3, y + 3, x + 3, y - 3, 2);
    g.setColour(Colour(0xffb6c8d4));
    Path arc;
    arc.addArc(x - 7, y - 7, 14, 14, 3.3f, 5.7f, true);
    g.strokePath(arc, PathStrokeType(1));
}
void panel(Graphics &g, Rectangle<float> r, bool blue = false, float radius = 20)
{
    g.setColour(black);
    g.fillRoundedRectangle(r.translated(0, 5), radius);
    g.setGradientFill(ColourGradient(blue ? Colour(0xff365975) : Colour(0xff596471), r.getX(), r.getY(),
                                     Colour(0xff101b25), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, radius);
    g.saveState();
    Path clip;
    clip.addRoundedRectangle(r, radius);
    g.reduceClipRegion(clip);
    for (int y = static_cast<int>(r.getY()); y < r.getBottom(); ++y)
    {
        const float v = (y % 3 == 0 ? .08f : y % 3 == 1 ? .015f : .035f);
        g.setColour(Colours::white.withAlpha(v));
        g.drawHorizontalLine(y, r.getX() + 2, r.getRight() - 2);
    }
    Random rng(17);
    for (int i = 0; i < 1800; ++i)
    {
        const float x = r.getX() + rng.nextFloat() * r.getWidth(),
                    y = r.getY() + rng.nextFloat() * r.getHeight();
        g.setColour(Colours::black.withAlpha(rng.nextFloat() * .13f));
        g.drawLine(x, y, std::min(r.getRight(), x + 8 + rng.nextFloat() * 100), y, .6f);
    }
    g.restoreState();
    g.setColour(Colour(0xffb5ccdd));
    g.drawRoundedRectangle(r.reduced(2), radius - 2, 1.5f);
    g.setColour(Colour(0xff0a1119));
    g.drawRoundedRectangle(r.reduced(7), radius - 5, 3);
    g.setColour(Colour(0xff6f889b));
    g.drawRoundedRectangle(r.reduced(9), radius - 7, .6f);
}
void well(Graphics &g, Rectangle<float> r, float radius = 8)
{
    g.setGradientFill(ColourGradient(Colour(0xff03070b), r.getX(), r.getY(), Colour(0xff111f29), r.getX(),
                                     r.getBottom(), false));
    g.fillRoundedRectangle(r, radius);
    g.setColour(Colour(0xff000000));
    g.drawRoundedRectangle(r, radius, 3);
    g.setColour(Colour(0xff728e9f));
    g.drawRoundedRectangle(r.reduced(1), radius, 1);
}
void icon(Graphics &g, String name, Rectangle<float> r, Colour colour)
{
    Graphics::ScopedSaveState saved(g);
    const float designHeight = (name == "folder" || name == "layers") ? 60.f
                               : (name == "undo" || name == "redo")   ? 46.f
                               : name == "play"                       ? 27.f
                                                                      : 36.f;
    const float scale = r.getHeight() / designHeight;
    g.addTransform(AffineTransform::scale(scale, scale, r.getCentreX(), r.getCentreY()));
    g.setColour(colour);
    Path p;
    auto c = r.getCentre();
    float x = c.x, y = c.y;
    if (name == "hold")
    {
        g.drawRoundedRectangle(x - 7, y - 2, 14, 13, 2, 2);
        g.drawRoundedRectangle(x - 4.5f, y - 11, 9, 12, 4, 2);
        g.fillEllipse(x - 1.5f, y + 2, 3, 4);
    }
    else if (name == "dice")
    {
        g.drawRoundedRectangle(x - 10, y - 10, 20, 20, 4, 2);
        g.fillEllipse(x - 6, y - 6, 4, 4);
        g.fillEllipse(x + 2, y + 2, 4, 4);
        g.fillEllipse(x - 2, y - 2, 4, 4);
    }
    else if (name == "crop")
    {
        p.startNewSubPath(x - 8, y - 12);
        p.lineTo(x - 8, y + 7);
        p.lineTo(x + 12, y + 7);
        p.startNewSubPath(x - 12, y - 7);
        p.lineTo(x + 8, y - 7);
        p.lineTo(x + 8, y + 12);
        g.strokePath(p, PathStrokeType(2));
    }
    else if (name == "drag")
    {
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j)
                g.fillEllipse(x - 5 + j * 8.f, y - 9 + i * 8.f, 3, 3);
    }
    else if (name == "folder")
    {
        p.startNewSubPath(x - 14, y - 8);
        p.lineTo(x - 4, y - 8);
        p.lineTo(x, y - 3);
        p.lineTo(x + 15, y - 3);
        p.lineTo(x + 12, y + 12);
        p.lineTo(x - 14, y + 12);
        p.closeSubPath();
        g.strokePath(p, PathStrokeType(2.5f));
    }
    else if (name == "undo" || name == "redo")
    {
        const float d = name == "undo" ? 1.f : -1.f;
        p.startNewSubPath(x + d * 8, y + 8);
        p.cubicTo(x + d * 18, y - 7, x - d * 4, y - 10, x - d * 6, y - 5);
        p.lineTo(x - d * 6, y - 12);
        p.startNewSubPath(x - d * 6, y - 5);
        p.lineTo(x + d * 1, y - 5);
        g.strokePath(p, PathStrokeType(3, PathStrokeType::curved, PathStrokeType::rounded));
    }
    else if (name == "back" || name == "next" || name == "play")
    {
        const float d = name == "back" ? -1.f : 1.f;
        p.addTriangle(x - d * 5, y - 8, x - d * 5, y + 8, x + d * 7, y);
        g.fillPath(p);
    }
    else if (name == "layers")
    {
        for (int i = 0; i < 3; ++i)
        {
            const float yy = y - 8 + i * 7.f;
            p.startNewSubPath(x - 14, yy);
            p.lineTo(x, yy - 7);
            p.lineTo(x + 14, yy);
            p.lineTo(x, yy + 7);
            p.closeSubPath();
        }
        g.strokePath(p, PathStrokeType(2));
    }
}
} // namespace
void SteelLook::drawButtonBackground(Graphics &g, Button &b, const Colour &, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(2);
    const Colour accent = Colour(static_cast<uint32>(
        static_cast<int64>(b.getProperties().getWithDefault("accent", static_cast<int64>(cyan.getARGB())))));
    const bool on = b.getToggleState();
    const bool primary = b.getProperties()["primary"];
    if (on || primary)
    {
        g.setColour((primary ? Colour(0xff004cff) : accent).withAlpha(.13f));
        g.fillRoundedRectangle(r.expanded(2), primary ? 14.f : 8.f);
    }
    g.setColour(black);
    g.fillRoundedRectangle(r.translated(0, 3), primary ? 14.f : 8.f);
    Colour top = primary ? Colour(0xff174dff) : on ? accent.darker(.7f) : Colour(0xff47535e);
    Colour bottom = primary ? Colour(0xff001b9b) : on ? accent.darker(2.2f) : Colour(0xff141b23);
    if (over)
    {
        top = top.brighter(.15f);
    }
    if (down)
    {
        std::swap(top, bottom);
    }
    g.setGradientFill(ColourGradient(top, 0, r.getY(), bottom, 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, primary ? 14.f : 8.f);
    g.setColour(on || primary ? accent : Colour(0xff97aab8));
    g.drawRoundedRectangle(r.reduced(1), primary ? 13.f : 7.f, on || primary ? 2.5f : 1.2f);
    g.setColour(Colours::black.withAlpha(.8f));
    g.drawRoundedRectangle(r.reduced(5), primary ? 10.f : 4.f, 1);
    g.setColour(Colours::white.withAlpha(.25f));
    g.drawHorizontalLine(static_cast<int>(r.getY() + 5), r.getX() + 10, r.getRight() - 10);
}
void SteelLook::drawButtonText(Graphics &g, TextButton &b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    if (b.getProperties()["dropdown"])
    {
        const float x = r.getRight() - r.getHeight() * .45f, y = r.getCentreY(), d = r.getHeight() * .12f;
        Path triangle;
        triangle.addTriangle(x - d, y - d * .5f, x + d, y - d * .5f, x, y + d);
        g.setColour(silver);
        g.fillPath(triangle);
        r.removeFromRight(r.getHeight() * .7f);
    }
    if (b.getProperties()["led"])
    {
        const float d = r.getHeight() * .42f, x = r.getRight() - d - 12, y = r.getCentreY() - d / 2;
        g.setColour(cyan.withAlpha(.15f));
        g.fillEllipse(x - 5, y - 5, d + 10, d + 10);
        g.setColour(b.getToggleState() ? cyan : Colour(0xff334751));
        g.fillEllipse(x, y, d, d);
        r.removeFromRight(d + 18);
    }
    const auto name = b.getProperties()["icon"].toString();
    if (name.isNotEmpty())
    {
        if (b.getButtonText().isNotEmpty())
        {
            icon(g, name, {r.getX() + 14, r.getY(), 38, r.getHeight()}, silver);
            r.removeFromLeft(44);
        }
        else
        {
            icon(g, name, r, b.getToggleState() ? Colour(0xffffd36d) : silver);
            return;
        }
    }
    const float size =
        static_cast<float>(static_cast<double>(b.getProperties().getWithDefault("size", 20.))) *
        b.getHeight() /
        static_cast<float>(static_cast<int>(b.getProperties().getWithDefault("baseHeight", b.getHeight())));
    text(g, b.getButtonText(), r.reduced(5), size,
         b.getToggleState() ? Colour(0xffe5fdff) : Colour(0xffe6e8ec));
}
Font SteelLook::getComboBoxFont(ComboBox &box)
{
    return font(box.getHeight() * .52f);
}
void SteelLook::drawComboBox(Graphics &g, int width, int height, bool, int, int, int, int, ComboBox &)
{
    auto r = Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height)).reduced(2);
    well(g, r, 7);
    g.setGradientFill(ColourGradient(Colour(0xff344450), 0, 2, Colour(0xff0b131b), 0, r.getBottom(), false));
    g.fillRoundedRectangle(r.reduced(3), 5);
    g.setColour(silver);
    g.drawRoundedRectangle(r, 7, 1);
    Path triangle;
    const auto x = width - 21.f, y = height * .5f;
    triangle.addTriangle(x - 6, y - 3, x + 6, y - 3, x, y + 4);
    g.fillPath(triangle);
}
void SteelLook::drawRotarySlider(Graphics &g, int x, int y, int w, int h, float position, float start,
                                 float end, Slider &slider)
{
    const float diameter = std::min(w, h) - 18.f;
    auto r = Rectangle<float>(diameter, diameter).withCentre({x + w * .5f, y + h * .5f});
    auto c = r.getCentre();
    const float radius = diameter * .5f;
    for (int tick = 0; tick <= 32; ++tick)
    {
        const float a = start + (end - start) * tick / 32;
        g.setColour(silver);
        g.drawLine(c.x + std::sin(a) * (radius + 4), c.y - std::cos(a) * (radius + 4),
                   c.x + std::sin(a) * (radius + 8), c.y - std::cos(a) * (radius + 8),
                   tick % 4 == 0 ? 1.7f : 1);
    }
    g.setColour(black);
    g.fillEllipse(r.translated(0, 5));
    g.setGradientFill(ColourGradient(Colour(0xffe8f3f6), r.getX(), r.getY(), Colour(0xff1a222a), r.getRight(),
                                     r.getBottom(), false));
    g.fillEllipse(r);
    g.setColour(Colour(0xff010509));
    g.drawEllipse(r, 2);
    auto inner = r.reduced(7);
    g.setGradientFill(ColourGradient(Colour(0xffc3cbd0), inner.getX(), inner.getY(), Colour(0xff18202a),
                                     inner.getRight(), inner.getBottom(), false));
    g.fillEllipse(inner);
    for (int i = 0; i < 80; ++i)
    {
        const float angle = i * MathConstants<float>::twoPi / 80;
        g.setColour(Colours::white.withAlpha(i % 2 ? .035f : .09f));
        g.drawLine(c.x, c.y, c.x + std::cos(angle) * (radius - 8), c.y + std::sin(angle) * (radius - 8), .6f);
    }
    g.setColour(Colour(0xffe1eff4));
    g.drawEllipse(inner, 1);
    const float centrePosition = slider.getProperties().getWithDefault("trim", false) ? .5f : .6f;
    const float value = static_cast<float>(slider.getValue());
    position =
        value <= 0 ? (value + 60) / 60 * centrePosition : centrePosition + value / 12 * (1 - centrePosition);
    const auto angle = start + position * (end - start);
    const Point<float> tip(c.x + std::sin(angle) * (radius - 8), c.y - std::cos(angle) * (radius - 8)),
        tail(c.x + std::sin(angle) * (radius * .33f), c.y - std::cos(angle) * (radius * .33f));
    g.setColour(cyan.withAlpha(.2f));
    g.drawLine({tail, tip}, 8);
    g.setColour(cyan);
    g.drawLine({tail, tip}, 4);
    g.setColour(Colours::white.withAlpha(.8f));
    g.drawLine({tail, tip}, 1);
}
TextButton &GrooveStackEditor::add(const String &label, Rectangle<int> box, std::function<void()> fn,
                                   Colour accent)
{
    auto b = std::make_unique<TextButton>(label);
    b->setLookAndFeel(&look);
    b->getProperties().set("baseHeight", box.getHeight());
    b->getProperties().set("accent", static_cast<int64>(accent.getARGB()));
    b->onClick = std::move(fn);
    b->setWantsKeyboardFocus(true);
    addAndMakeVisible(*b);
    buttons.push_back({std::move(b), box});
    return *buttons.back().button;
}
GrooveStackEditor::GrooveStackEditor(GrooveStackProcessor &p) : AudioProcessorEditor(p), processor(p)
{
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(1000, 667, 1920, 1280);
    getConstrainer()->setFixedAspectRatio(1.5);
    setSize(1380, 920);
    auto &bpm = add("127.00 BPM", {628, 18, 212, 46},
                    [this]
                    {
                        PopupMenu m;
                        for (int v = 110; v <= 140; ++v)
                            m.addItem(v, String(v) + " BPM");
                        m.showMenuAsync(PopupMenu::Options(),
                                        [safe = Component::SafePointer<GrooveStackEditor>(this)](int v)
                                        {
                                            if (safe && v)
                                                safe->processor.edit([v](auto &s) { s.bpm = v; });
                                        });
                    });
    bpm.getProperties().set("size", 29.);
    bpm.setTooltip("Fallback tempo. Host tempo takes priority during playback.");
    key = &add("KEY", {911, 18, 116, 46}, [this] { processor.edit([](auto &s) { s.key = !s.key; }); });
    key->getProperties().set("led", true);
    key->setTitle("Key Lock");
    key->setTooltip(
        "Key Lock: exact-key tonal loops first, otherwise transpose same-mode loops. Held lanes stay fixed.");
    for (int i = 0; i < 12; ++i)
        root.addItem(StringArray{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}[i], i + 1);
    root.setSelectedId(processor.state.root + 1, dontSendNotification);
    root.onChange = [this] { processor.edit([this](auto &s) { s.root = root.getSelectedId() - 1; }); };
    mode.addItem("MINOR", 1);
    mode.addItem("MAJOR", 2);
    mode.setSelectedId(processor.state.mode + 1, dontSendNotification);
    mode.onChange = [this] { processor.edit([this](auto &s) { s.mode = mode.getSelectedId() - 1; }); };
    for (auto *c : {&root, &mode})
    {
        c->setLookAndFeel(&look);
        c->setColour(ComboBox::backgroundColourId, Colour(0xff17222d));
        c->setColour(ComboBox::outlineColourId, silver);
        addAndMakeVisible(c);
    }
    auto &undo = add("", {1369, 18, 57, 46}, [this] { processor.undo(); });
    undo.getProperties().set("icon", "undo");
    undo.setTooltip("Undo / Cmd/Ctrl Z");
    auto &redo = add("", {1439, 18, 57, 46}, [this] { processor.redo(); });
    redo.getProperties().set("icon", "redo");
    redo.setTooltip("Redo / Shift Cmd/Ctrl Z");
    auto &fx = add("FX", {49, 122, 65, 36}, [this] { fxMenu(0); });
    fx.setToggleState(true, dontSendNotification);
    fx.setTooltip("Lane filters and pan");
    add("MONO", {127, 122, 68, 36},
        [this]
        {
            auto *p = processor.parameters.getParameter("mono");
            p->setValueNotifyingHost(1);
        })
        .getProperties()
        .set("size", 14.);
    add("STEREO", {206, 122, 72, 36},
        [this]
        {
            auto *p = processor.parameters.getParameter("mono");
            p->setValueNotifyingHost(0);
        })
        .getProperties()
        .set("size", 14.);
    for (int l = 0; l < gs::laneCount; ++l)
    {
        const int y = 178 + l * 52;
        auto colour = Colour(gs::colours[static_cast<size_t>(l)]);
        auto &role =
            add(gs::roles[static_cast<size_t>(l)], {48, y, 153, 43}, [this, l] { laneMenu(l); }, colour);
        role.setToggleState(true, dontSendNotification);
        role.getProperties().set("size", 23.);
        role.setTooltip("Edit crop, length and beat nudge");
        auto &mute = add("M", {209, y + 3, 37, 37}, [] {});
        auto &solo = add("S", {251, y + 3, 37, 37}, [] {});
        mute.setClickingTogglesState(true);
        solo.setClickingTogglesState(true);
        buttonAttachments.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
            processor.parameters, "mute" + String(l), mute));
        buttonAttachments.push_back(std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
            processor.parameters, "solo" + String(l), solo));
        auto &back = add("", {930, y + 3, 34, 37}, [this, l]
                         { processor.edit([l](auto &s) { --s.lanes[static_cast<size_t>(l)].nudge; }); });
        back.getProperties().set("icon", "back");
        back.setTooltip("Nudge source start back one beat");
        auto &next = add("", {964, y + 3, 34, 37}, [this, l]
                         { processor.edit([l](auto &s) { ++s.lanes[static_cast<size_t>(l)].nudge; }); });
        next.getProperties().set("icon", "next");
        next.setTooltip("Nudge source start forward one beat");
        auto &crop = add("", {1007, y + 3, 38, 37}, [this, l] { laneMenu(l); });
        crop.getProperties().set("icon", "crop");
        crop.setTooltip("Crop start and phrase length");
        holds[static_cast<size_t>(l)] = &add(
            "", {1053, y + 3, 38, 37},
            [this, l]
            {
                processor.edit(
                    [l](auto &s)
                    {
                        auto &lane = s.lanes[static_cast<size_t>(l)];
                        lane.held = !lane.held;
                    });
            },
            Colour(0xffffbe36));
        holds[static_cast<size_t>(l)]->getProperties().set("icon", "hold");
        holds[static_cast<size_t>(l)]->setTooltip("Hold / preserve this lane on Generate");
        auto &shuffle = add("", {1099, y + 3, 38, 37}, [this, l] { processor.generate(l); });
        shuffle.getProperties().set("icon", "dice");
        shuffle.setTooltip("Shuffle this lane");
        auto &drag = add("", {1143, y + 3, 29, 37}, [this, l] { startDrag(l); });
        drag.getProperties().set("icon", "drag");
        drag.setTooltip("Render this stem; click again to drag");
        waves[static_cast<size_t>(l)] = std::make_unique<Wave>(*this, l);
        addAndMakeVisible(*waves[static_cast<size_t>(l)]);
        gain[static_cast<size_t>(l)] = std::make_unique<Slider>();
        auto &knob = *gain[static_cast<size_t>(l)];
        knob.setLookAndFeel(&look);
        knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        knob.setRotaryParameters(MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        knob.setDoubleClickReturnValue(true, 0);
        knob.setTooltip(gs::roles[static_cast<size_t>(l)] + " level / double click to reset");
        addAndMakeVisible(knob);
        gainAttachments.push_back(std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(
            processor.parameters, "gain" + String(l), knob));
    }
    auto &pack = add("ADD PACK", {1241, 129, 263, 59}, [this] { pickPack(); });
    pack.getProperties().set("icon", "folder");
    pack.getProperties().set("size", 24.);
    pack.setTooltip("Import a linked folder, ZIP archive or audio files");
    for (int i = 0; i < 2; ++i)
    {
        auto &b = add(i ? "Garage Grooves" : "Disco Tools", {1241, 208 + i * 62, 263, 48},
                      [this, i] { packMenu(i); });
        b.getProperties().set("size", 21.);
        b.getProperties().set("dropdown", true);
    }
    auto &generate = add("GENERATE", {1236, 349, 278, 96}, [this] { processor.generate(); });
    generate.getProperties().set("primary", true);
    generate.getProperties().set("size", 37.);
    auto &dragAll = add("DRAG ALL", {1241, 469, 263, 61}, [this] { startDrag(-1); });
    dragAll.getProperties().set("icon", "layers");
    dragAll.getProperties().set("size", 24.);
    dragAll.setTooltip("Prepare aligned stems; click again for native multi-file drag");
    for (int b = 0; b < 4; ++b)
    {
        const int count = 1 << b;
        add(String(count), {175 + b * 79, 943, 75, 47},
            [this, count] { processor.edit([count](auto &s) { s.bars = count; }); });
    }
    for (int i = 0; i < 4; ++i)
        add(StringArray{"OFF", "S", "M", "L"}[i], {731 + i * 79, 943, 75, 47},
            [this, i] { processor.edit([i](auto &s) { s.transient = i; }); });
    trim.getProperties().set("trim", true);
    trim.setLookAndFeel(&look);
    trim.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    trim.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    trim.setDoubleClickReturnValue(true, 0);
    addAndMakeVisible(trim);
    trimAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(processor.parameters,
                                                                                      "master", trim);
    play = &add("", {1242, 319, 39, 27}, [this] { processor.audition = !processor.audition.load(); });
    play->getProperties().set("icon", "play");
    play->setTooltip("Local audition / Space");
    add("DEMO", {1287, 319, 73, 27}, [this] { processor.loadDemo(); }).getProperties().set("size", 14.);
    add("SESSION", {1368, 319, 136, 27}, [this] { sessionMenu(); }).getProperties().set("size", 14.);
    resized();
    startTimerHz(30);
}
GrooveStackEditor::~GrooveStackEditor()
{
    stopTimer();
    for (auto &c : buttons)
        c.button->setLookAndFeel(nullptr);
    for (auto &k : gain)
        k->setLookAndFeel(nullptr);
    trim.setLookAndFeel(nullptr);
    root.setLookAndFeel(nullptr);
    mode.setLookAndFeel(nullptr);
}
Rectangle<int> GrooveStackEditor::scaled(Rectangle<int> r) const
{
    const float s = getWidth() / 1536.f;
    return Rectangle<float>(r.toFloat() * s).toNearestInt();
}
void GrooveStackEditor::resized()
{
    for (auto &b : buttons)
        b.button->setBounds(scaled(b.box));
    root.setBounds(scaled({1041, 20, 101, 43}));
    mode.setBounds(scaled({1157, 20, 145, 43}));
    for (int l = 0; l < gs::laneCount; ++l)
    {
        if (waves[static_cast<size_t>(l)])
            waves[static_cast<size_t>(l)]->setBounds(scaled({304, 179 + l * 52, 613, 47}));
        if (gain[static_cast<size_t>(l)])
            gain[static_cast<size_t>(l)]->setBounds(scaled({80 + l * 122, 724, 105, 103}));
    }
    trim.setBounds(scaled({1228, 931, 72, 72}));
}
void GrooveStackEditor::paint(Graphics &raw)
{
    Graphics::ScopedSaveState save(raw);
    raw.addTransform(AffineTransform::scale(getWidth() / 1536.f));
    auto &g = raw;
    g.fillAll(Colour(0xff03080c));
    panel(g, {1, 2, 1533, 77});
    panel(g, {3, 91, 1205, 820}, true);
    panel(g, {1214, 91, 319, 820});
    panel(g, {1, 921, 1533, 96});
    g.setFont(font(60).withHorizontalScale(1.12f));
    g.setColour(black);
    g.drawText("GROOVESTACK", Rectangle<float>(84, 13, 480, 61), Justification::centredLeft);
    g.setGradientFill(ColourGradient(Colour(0xfffafcff), 84, 20, Colour(0xff9ba4ac), 84, 66, false));
    g.drawText("GROOVESTACK", Rectangle<float>(84, 8, 480, 61), Justification::centredLeft);
    for (float x : {574.f, 874.f, 1339.f})
    {
        g.setColour(silver);
        g.drawLine(x, 20, x, 61, 1.4f);
    }
    screw(g, 28, 38);
    screw(g, 1512, 38);
    well(g, {22, 109, 1171, 547}, 30);
    g.setColour(Colour(0xff7aadc6));
    g.drawRoundedRectangle({25, 112, 1165, 541}, 28, 1);

    for (int b = 0; b < processor.state.bars; ++b)
    {
        const float x = 313 + b * 604.f / processor.state.bars;
        text(g, String(b + 1), {x - 11, 122, 24, 25}, 23);
        g.setColour(silver);
        g.drawLine(x, 151, x, 171, 1);
        for (int j = 1; j < 8; ++j)
        {
            const float xx = x + j * 604.f / (processor.state.bars * 8);
            if (xx < 917)
                g.drawLine(xx, 157, xx, 165, .7f);
        }
    }
    g.setColour(silver);
    g.drawLine(313, 164, 916, 164, 1);
    for (int l = 0; l < gs::laneCount; ++l)
    {
        const float y = 179 + l * 52.f;
        Rectangle<float> r(304, y, 613, 47);
        well(g, r, 4);
        g.setColour(Colour(0xff233b49));
        for (int b = 0; b <= 16; ++b)
        {
            const float x = r.getX() + b * r.getWidth() / 16;
            g.drawLine(x, y + 1, x, y + 46, b % 4 == 0 ? 1.f : .45f);
        }
        auto colour = Colour(gs::colours[static_cast<size_t>(l)]);
        const auto &lane = processor.state.lanes[static_cast<size_t>(l)];
        if (lane.asset)
        {
            Path wave;
            const auto &a = *lane.asset;
            const float centre = r.getCentreY(), height = r.getHeight() * .43f;
            auto peakAt = [&](size_t x)
            {
                const double sourceBeats = a.audio.getNumSamples() / a.rate * a.metadata.bpm / 60.;
                const double phraseBeats =
                    4. * std::min({lane.bars, processor.state.bars, std::max(1, a.metadata.bars)});
                double sourceBeat = lane.cropBar * 4. + lane.nudge +
                                    std::fmod(x * processor.state.bars * 4. / a.peaks.size(), phraseBeats);
                double phase = std::fmod(sourceBeat / sourceBeats, 1.);
                if (phase < 0)
                    phase += 1.;
                return a.peaks[std::min(a.peaks.size() - 1, static_cast<size_t>(phase * a.peaks.size()))];
            };
            wave.startNewSubPath(r.getX(), centre);
            for (size_t x = 0; x < a.peaks.size(); ++x)
                wave.lineTo(r.getX() +
                                static_cast<float>(x) * r.getWidth() / static_cast<float>(a.peaks.size() - 1),
                            centre - peakAt(x) * height * 1.7f);
            for (int x = static_cast<int>(a.peaks.size()) - 1; x >= 0; --x)
                wave.lineTo(r.getX() + x * r.getWidth() / static_cast<float>(a.peaks.size() - 1),
                            centre + peakAt(static_cast<size_t>(x)) * height * 1.7f);
            wave.closeSubPath();
            g.saveState();
            g.reduceClipRegion(r.toNearestInt());
            g.setColour(colour.withAlpha(.12f));
            g.strokePath(wave, PathStrokeType(4));
            g.setColour(colour);
            g.fillPath(wave);
            g.restoreState();
            if (lane.pitch != 0)
                text(g, (lane.pitch > 0 ? "+" : "") + String(lane.pitch) + " st", {850, y + 1, 61, 13}, 10,
                     Colour(0xffe8faff), Justification::centredRight);
            const auto fit = gs::matchKey(lane.asset->metadata, l, processor.state.root, processor.state.mode,
                                          processor.state.key);
            if (lane.held && (!fit.allowed || fit.semitones != lane.pitch))
                text(g, "HELD / KEY UNCHANGED", {694, y + 31, 216, 14}, 10, Colour(0xffffbe36),
                     Justification::centredRight);
        }
        else
        {
            const bool keyBlocked =
                processor.state.key && (l == 1 || l == 7 || l == 8) &&
                std::any_of(processor.assets.begin(), processor.assets.end(),
                            [l](const auto &a) { return a->metadata.eligible && a->metadata.role == l; });
            text(g,
                 keyBlocked ? "NO KEY-COMPATIBLE LOOPS / CHOOSE ANOTHER KEY"
                            : "IMPORT A PACK TO FILL THIS LANE",
                 r, 12, Colour(0xff496171));
            g.setColour(colour.withAlpha(.4f));
            g.drawLine(305, y + 23, 916, y + 23, .7f);
        }
    }
    if (processor.audition || processor.phase.load() > 0)
    {
        const float x = 304 + static_cast<float>(processor.phase.load()) * 613;
        g.setColour(cyan.withAlpha(.13f));
        g.fillRect(x - 5, 172.f, 10.f, 476.f);
        g.setColour(cyan);
        g.fillRect(x - 1.5f, 172.f, 3.f, 476.f);
    }
    panel(g, {26, 675, 1166, 213}, false, 24);
    well(g, {37, 687, 1144, 188}, 15);
    for (auto p : {Point<float>{51, 700}, {1169, 700}, {51, 863}, {1169, 863}})
        screw(g, p.x, p.y);
    for (int l = 0; l < gs::laneCount; ++l)
    {
        const float x = 80 + l * 122.f;
        text(g,
             String(std::abs(gain[static_cast<size_t>(l)]->getValue()) < .05
                        ? 0.
                        : gain[static_cast<size_t>(l)]->getValue(),
                    1) +
                 " dB",
             {x - 4, 693, 114, 27}, 18);
        text(g, String::fromUTF8("-∞"), {x - 4, 812, 40, 23}, 16);
        text(g, "+12", {x + 65, 812, 48, 23}, 16);
        text(g, gs::roles[static_cast<size_t>(l)], {x - 7, 835, 119, 29}, 21);
    }
    panel(g, {1233, 550, 281, 338}, false, 25);
    well(g, {1247, 564, 252, 307}, 12);
    text(g, "MASTER", {1281, 571, 190, 31}, 22);
    for (auto p : {Point<float>{1259, 574}, {1489, 574}, {1259, 856}, {1489, 856}})
        screw(g, p.x, p.y);
    for (int c = 0; c < 2; ++c)
    {
        const float x = 1327 + c * 70.f;
        well(g, {x, 608, 57, 223});
        const float value = processor.meters[static_cast<size_t>(c)].load();
        const float db = Decibels::gainToDecibels(value, -60.f);
        for (int seg = 0; seg < 22; ++seg)
        {
            const float y = 813 - seg * 9.f;
            const bool on = db > -48 + seg * 2.4f;
            Colour col = seg > 18   ? Colour(0xffff5443)
                         : seg > 14 ? Colour(0xffffd82e)
                         : seg > 9  ? Colour(0xff88ed31)
                                    : Colour(0xff00e9a6);
            g.setColour(on ? col : col.withAlpha(.055f));
            g.fillRect(x + 13, y, 31.f, 6.f);
            if (on)
            {
                g.setColour(col.withAlpha(.1f));
                g.fillRect(x + 9, y - 2, 39.f, 10.f);
            }
        }
        text(g, c ? "R" : "L", {x + 10, 837, 36, 25}, 18);
    }
    for (int i = 0; i < 8; ++i)
        text(g, StringArray{"0", "-6", "-12", "-18", "-24", "-36", "-48", ""}[i],
             {1279, 601 + i * 30.f, 43, 24}, 15, silver, Justification::centredRight);
    text(g, "BARS", {49, 947, 118, 39}, 22);
    text(g, "TRANSIENTS", {568, 947, 147, 39}, 21);
    text(g, "TRIM", {1122, 947, 91, 39}, 22);
    well(g, {1310, 946, 107, 39});
    text(g, String(std::abs(trim.getValue()) < .05 ? 0. : trim.getValue(), 1) + " dB", {1310, 947, 107, 37},
         20);
    for (float x : {531.f, 1094.f})
    {
        g.setColour(silver);
        g.drawLine(x, 938, x, 995, 1.3f);
    }
    screw(g, 28, 968);
    screw(g, 1512, 968);
    text(g, processor.status, {48, 892, 1125, 16}, 12, processor.busy ? cyan : Colour(0xff9ab3c5),
         Justification::centredLeft);
    if (processor.meters[0].load() > 1 || processor.meters[1].load() > 1)
        text(g, "CLIP", {1407, 572, 67, 23}, 12, Colour(0xffff5a4d));
}
void GrooveStackEditor::timerCallback()
{
    key->setToggleState(processor.state.key, dontSendNotification);
    play->setToggleState(processor.audition, dontSendNotification);
    for (int l = 0; l < gs::laneCount; ++l)
        holds[static_cast<size_t>(l)]->setToggleState(processor.state.lanes[static_cast<size_t>(l)].held,
                                                      dontSendNotification);
    key->setEnabled(!processor.busy);
    root.setEnabled(!processor.busy);
    mode.setEnabled(!processor.busy);
    if (!processor.busy)
    {
        root.setSelectedId(processor.state.root + 1, dontSendNotification);
        mode.setSelectedId(processor.state.mode + 1, dontSendNotification);
    }
    StringArray packs;
    for (auto &a : processor.assets)
        packs.addIfNotAlreadyThere(a->pack);
    for (auto &b : buttons)
    {
        if (b.box.getX() == 1241 && (b.box.getY() == 208 || b.box.getY() == 270))
        {
            const int i = (b.box.getY() - 208) / 62;
            b.button->setButtonText(i < packs.size() ? packs[i] : "No pack loaded");
        }
        if (b.box.getY() == 943)
        {
            if (b.box.getX() < 500)
                b.button->setToggleState(b.button->getButtonText().getIntValue() == processor.state.bars,
                                         dontSendNotification);
            else
            {
                const int i = (b.box.getX() - 731) / 79;
                b.button->setToggleState(i == processor.state.transient, dontSendNotification);
            }
        }
        if (b.box.getX() == 628)
            b.button->setButtonText(String(processor.hostBpm.load(), 2) + " BPM");
    }
    repaint();
}
void GrooveStackEditor::pickPack()
{
    PopupMenu m;
    m.addItem(1, "Import folder and all subfolders...");
    m.addItem(2, "Import ZIP / audio files...");
    m.addItem(3, "Cancel current import", processor.busy);
    m.showMenuAsync(
        PopupMenu::Options(),
        [safe = Component::SafePointer<GrooveStackEditor>(this)](int choice)
        {
            if (!safe || !choice)
                return;
            if (choice == 3)
            {
                safe->processor.cancelImport();
                return;
            }
            safe->chooser = std::make_unique<FileChooser>(
                choice == 1 ? "Choose pack folder - all subfolders are included" : "Add ZIP or audio files",
                File(), choice == 1 ? "*" : "*.zip;*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
            safe->chooser->launchAsync(FileBrowserComponent::openMode |
                                           (choice == 1 ? FileBrowserComponent::canSelectDirectories |
                                                              FileBrowserComponent::canSelectMultipleItems
                                                        : FileBrowserComponent::canSelectFiles |
                                                              FileBrowserComponent::canSelectMultipleItems),
                                       [safe](const FileChooser &f)
                                       {
                                           if (!safe)
                                               return;
                                           StringArray paths;
                                           for (auto &file : f.getResults())
                                               paths.add(file.getFullPathName());
                                           if (!paths.isEmpty())
                                               safe->processor.import(paths);
                                       });
        });
}
void GrooveStackEditor::laneMenu(int l)
{
    const auto &lane = processor.state.lanes[static_cast<size_t>(l)];
    PopupMenu m;
    m.addSectionHeader(gs::roles[static_cast<size_t>(l)] + " / 4/4 source");
    if (lane.asset)
    {
        m.addSectionHeader(lane.asset->metadata.reason);
        m.addSectionHeader(lane.asset->pack + " / " + String(lane.asset->metadata.bpm) + " BPM");
    }
    PopupMenu lengths;
    for (int v : {1, 2, 4, 8})
        lengths.addItem(v, String(v) + " bars", true, lane.bars == v);
    m.addSubMenu("Phrase length", lengths);
    PopupMenu starts;
    for (int v = 0; v < 8; ++v)
        starts.addItem(100 + v, "Bar " + String(v + 1), true, lane.cropBar == v);
    m.addSubMenu("Crop starts at", starts);
    m.addItem(201, "Reset beat nudge (" + String(lane.nudge) + ")");
    m.addItem(202, "Lane filters and pan...");
    m.addItem(203, "Render stem");
    m.showMenuAsync(PopupMenu::Options(),
                    [safe = Component::SafePointer<GrooveStackEditor>(this), l](int v)
                    {
                        if (!safe || !v)
                            return;
                        if (v == 202)
                        {
                            safe->fxMenu(l);
                            return;
                        }
                        if (v == 203)
                        {
                            safe->startDrag(l);
                            return;
                        }
                        safe->processor.edit(
                            [l, v](auto &s)
                            {
                                auto &a = s.lanes[static_cast<size_t>(l)];
                                if (v < 10)
                                    a.bars = v;
                                else if (v < 108)
                                    a.cropBar = v - 100;
                                else
                                    a.nudge = 0;
                            });
                    });
}
void GrooveStackEditor::fxMenu(int l)
{
    PopupMenu m;
    m.addSectionHeader(gs::roles[static_cast<size_t>(l)] + " / lane processing");
    for (int i = 0; i < gs::laneCount; ++i)
        m.addItem(100 + i, "Inspect " + gs::roles[static_cast<size_t>(i)]);
    m.addSeparator();
    m.addItem(1, "High pass 20 Hz / bypass");
    m.addItem(2, "High pass 120 Hz");
    m.addItem(3, "Low pass 20 kHz / bypass");
    m.addItem(4, "Low pass 8 kHz");
    m.addItem(5, "Pan left");
    m.addItem(6, "Pan centre");
    m.addItem(7, "Pan right");
    m.showMenuAsync(PopupMenu::Options(),
                    [safe = Component::SafePointer<GrooveStackEditor>(this), l](int v)
                    {
                        if (!safe || v == 0)
                            return;
                        if (v >= 100)
                        {
                            safe->fxMenu(v - 100);
                            return;
                        }
                        const auto id = (v < 3 ? "hp" : v < 5 ? "lp" : "pan") + String(l);
                        auto *param = safe->processor.parameters.getParameter(id);
                        const float actual = v == 1   ? 20.f
                                             : v == 2 ? 120.f
                                             : v == 3 ? 20000.f
                                             : v == 4 ? 8000.f
                                             : v == 5 ? -1.f
                                             : v == 6 ? 0.f
                                                      : 1.f;
                        param->beginChangeGesture();
                        param->setValueNotifyingHost(param->convertTo0to1(actual));
                        param->endChangeGesture();
                    });
}
void GrooveStackEditor::startDrag(int lane)
{
    if (processor.busy)
        return;
    const auto signature =
        processor.parameters.copyState().toXmlString() + String(processor.hostBpm.load(), 4);
    if (processor.exportFiles.isEmpty() || preparedLane != lane || signature != preparedParameters)
    {
        preparedLane = lane;
        preparedParameters = signature;
        processor.exportStems(lane);
        return;
    }
    DragAndDropContainer::performExternalDragDropOfFiles(processor.exportFiles, false, this);
}
void GrooveStackEditor::packMenu(int index)
{
    StringArray packs;
    for (auto &a : processor.assets)
        packs.addIfNotAlreadyThere(a->pack);
    PopupMenu m;
    m.addSectionHeader("Active sample pool");
    for (int i = 0; i < packs.size(); ++i)
    {
        const auto count = std::count_if(processor.assets.begin(), processor.assets.end(),
                                         [&](const auto &a) { return a->pack == packs[i]; });
        m.addItem(i + 1, packs[i] + " (" + String(static_cast<int>(count)) + " samples)", true, true);
    }
    if (packs.isEmpty())
        m.addItem(1, "Load original demo loops");
    m.addSeparator();
    m.addItem(100, "Reveal completed exports", !processor.exportFiles.isEmpty());
    m.showMenuAsync(
        PopupMenu::Options(),
        [safe = Component::SafePointer<GrooveStackEditor>(this), empty = packs.isEmpty(), index](int v)
        {
            ignoreUnused(index);
            if (!safe)
                return;
            if (v == 100)
                File(safe->processor.exportFiles[0]).revealToUser();
            else if (v && empty)
                safe->processor.loadDemo();
        });
}
void GrooveStackEditor::sessionMenu()
{
    PopupMenu m;
    m.addItem(1, "Save session...");
    m.addItem(2, "Open session...");
    m.addItem(3, "Choose export folder...");
    m.showMenuAsync(
        PopupMenu::Options(),
        [safe = Component::SafePointer<GrooveStackEditor>(this)](int v)
        {
            if (!safe || !v)
                return;
            safe->chooser = std::make_unique<FileChooser>(
                v == 1 ? "Save GrooveStack session" : "Open GrooveStack session", File(), "*.groovestack");
            safe->chooser->launchAsync(
                v == 3 ? FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories
                       : (v == 1 ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                                 : FileBrowserComponent::openMode) |
                             FileBrowserComponent::canSelectFiles,
                [safe, v](const FileChooser &f)
                {
                    if (!safe || f.getResult() == File())
                        return;
                    if (v == 1)
                        safe->processor.saveSession(f.getResult().withFileExtension("groovestack"));
                    else if (v == 3)
                    {
                        safe->processor.exportDirectory = f.getResult();
                        safe->processor.exportFiles.clear();
                    }
                    else
                        safe->processor.openSession(f.getResult());
                });
        });
}
bool GrooveStackEditor::keyPressed(const KeyPress &k)
{
    if (k.getKeyCode() == KeyPress::spaceKey)
    {
        processor.audition = !processor.audition.load();
        return true;
    }
    if (k.getModifiers().isCommandDown() && k.getTextCharacter() == 'z')
    {
        if (k.getModifiers().isShiftDown())
            processor.redo();
        else
            processor.undo();
        return true;
    }
    return false;
}
void GrooveStackEditor::Wave::mouseDown(const MouseEvent &e)
{
    if (e.mods.isPopupMenu())
        editor.laneMenu(lane);
}
void GrooveStackEditor::Wave::mouseDrag(const MouseEvent &e)
{
    if (e.getDistanceFromDragStart() > 10)
        editor.startDrag(lane);
}
