#include "Panels.h"
#include "Params.h"

namespace pg::ui
{
namespace
{
// Level meter scale: -60 dBFS .. 0 dBFS -> 0 .. 1.
float levelToMeter (float lin) { return juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (lin, -100.0f) / 60.0f); }

// Peak hold with fall-back for meters (called at 30 Hz).
float ballistic (float shown, float target, float fall = 0.82f) { return target > shown ? target : shown * fall + target * (1.0f - fall); }
} // namespace

// ================================================================ ModulePanel
ModulePanel::ModulePanel (juce::AudioProcessorValueTreeState& state, const juce::String& k, const juce::String& t,
                          const juce::String& tg, const juce::String& powerParam, bool leaf)
    : apvts (state), key (k), title (t), tag (tg), leafDeco (leaf)
{
    addAndMakeVisible (power);
    setHint (power, "power", "POWER");
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, powerParam, power);
    power.setTooltip (t + " on / off");
}

bool ModulePanel::getHint (juce::Point<int>, juce::String& k, juce::String& label) const
{
    k = key;
    label = title.toUpperCase();
    return true;
}

void ModulePanel::addBody (juce::Component& c)
{
    addAndMakeVisible (c);
    body.push_back (&c);
}

void ModulePanel::refresh()
{
    const bool on = power.getToggleState();
    if (on != lastOn)
    {
        lastOn = on;
        for (auto* c : body)
            c->setAlpha (on ? 1.0f : 0.38f);
    }
}

juce::Point<int> ModulePanel::rowSize (std::initializer_list<Knob*> knobs, float diameter, float zz, float gap)
{
    int w = 0, h = 0;
    for (auto* k : knobs)
    {
        k->setGeometry (diameter, zz);
        const auto s = k->preferredSize();
        w += s.x;
        h = juce::jmax (h, s.y);
    }
    w += juce::roundToInt (gap * (float) (knobs.size() - 1));
    return { w, h };
}

int ModulePanel::layoutRow (std::initializer_list<Knob*> knobs, juce::Rectangle<int> area, int y, float diameter, float gap)
{
    const auto size = rowSize (knobs, diameter, z, gap);
    float x = (float) area.getCentreX() - (float) size.x * 0.5f;
    for (auto* k : knobs)
    {
        const auto s = k->preferredSize();
        k->setBounds (juce::roundToInt (x), y + size.y - s.y, s.x, s.y); // align on the bottom
        x += (float) s.x + gap;
    }
    return size.y;
}

void ModulePanel::resized()
{
    const int pw = juce::roundToInt (28.0f * z);
    power.setBounds (juce::roundToInt (18.0f * z), juce::roundToInt (9.0f * z), pw, pw);
    auto b = getLocalBounds();
    b.removeFromTop (juce::roundToInt (40.0f * z));
    b = b.reduced (juce::roundToInt (12.0f * z), 0);
    b.removeFromBottom (juce::roundToInt (10.0f * z));
    layoutBody (b);
}

void ModulePanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float rad = 14.0f * z;
    juce::Path frame;
    frame.addRoundedRectangle (r, rad);
    juce::DropShadow (col::plum.withAlpha (0.10f), juce::roundToInt (8.0f * z), { 0, juce::roundToInt (3.0f * z) }).drawForPath (g, frame);
    g.setGradientFill (juce::ColourGradient (col::panelTop, 0, r.getY(), col::panelBottom, 0, r.getBottom(), false));
    g.fillPath (frame);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawRoundedRectangle (r.reduced (2.0f), rad - 2.0f, 3.0f);
    g.setColour (col::line);
    g.drawRoundedRectangle (r, rad, 1.0f);

    // Screws
    for (float sx : { r.getX() + 8.0f * z, r.getRight() - 15.0f * z })
    {
        auto s = juce::Rectangle<float> (sx, r.getY() + 8.0f * z, 7.0f * z, 7.0f * z);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, s.getX() + s.getWidth() * 0.35f, s.getY() + s.getHeight() * 0.35f,
                                                 juce::Colour (0xffd8b9d2), s.getRight(), s.getBottom(), true));
        g.fillEllipse (s);
        g.setColour (juce::Colour (0xffc9a3c3));
        g.drawEllipse (s, 1.0f);
    }

    // Title and tag
    const float hy = 9.0f * z, hh = 28.0f * z;
    g.setColour (col::deep);
    g.setFont (font (13.0f * z, Weight::Black).withExtraKerningFactor (0.12f));
    g.drawText (title.toUpperCase(), juce::Rectangle<float> (54.0f * z, hy, r.getWidth() * 0.6f, hh), juce::Justification::centredLeft, false);
    if (tag.isNotEmpty())
    {
        g.setColour (col::lav2);
        g.setFont (font (10.0f * z, Weight::ExtraBold).withExtraKerningFactor (0.08f));
        g.drawText (tag, juce::Rectangle<float> (r.getWidth() * 0.3f, hy, r.getWidth() * 0.7f - 28.0f * z, hh), juce::Justification::centredRight, false);
    }

    if (leafDeco)
        drawImageW (g, Images::get().leaf, r.getRight() - 32.0f * z, r.getBottom() - 30.0f * z, 30.0f * z, 0.9f);
}

// ================================================================ EQ
EqPanel::EqPanel (juce::AudioProcessorValueTreeState& s, std::function<double()> sampleRate)
    : ModulePanel (s, "eq", "Bus EQ", "", "eq_on", true),
      display (s, std::move (sampleRate)),
      freq (s, params::bandId (0, "freq"), "FREQ"), gain (s, params::bandId (0, "gain"), "GAIN"), q (s, params::bandId (0, "q"), "Q x10"),
      hp (s, "eq_hp", "LOW CUT"), lp (s, "eq_lp", "HIGH CUT"), out (s, "eq_out", "TRIM")
{
    for (juce::Component* c : { (juce::Component*) &display, (juce::Component*) &bandSel, (juce::Component*) &target,
                                (juce::Component*) &phase, (juce::Component*) &os, (juce::Component*) &slope, (juce::Component*) &freq, (juce::Component*) &gain,
                                (juce::Component*) &q, (juce::Component*) &hp, (juce::Component*) &lp, (juce::Component*) &out })
        addBody (*c);

    slope.bind (s, "eq_hp_slope");
    bandSel.setHints ({ "band", "band", "band", "band" }, "BAND");
    target.setHints ({ "tgt0", "tgt1", "tgt2" });
    target.bind (s, "eq_view");
    target.onChange = [this] (int) { selectBand (band); };
    phase.bind (s, "eq_phase");
    os.bind (s, "eq_os");
    phase.setHints ({ "minimum", "linear" });
    os.setHints ({ "eqos", "eqos", "eqos" });
    slope.setHints ({ "slope0", "slope1" }, "CUT");
    setHint (display, "eqgraph", "EQ GRAPH");
    bandSel.onChange = [this] (int b) { selectBand (b); };
    display.onSelectBand = [this] (int b) { selectBand (b); };
    selectBand (0);
}

void EqPanel::selectBand (int b)
{
    band = juce::jlimit (0, 3, b);
    bandSel.setSelected (band, false);
    display.setSelectedBand (band);
    bank = target.getSelected();
    const int id = band + bank*4;
    freq.bind (params::bandId (id, "freq"));
    gain.bind (params::bandId (id, "gain"));
    q.bind (params::bandId (id, "q"));
    display.refresh();
}

void EqPanel::refresh()
{
    ModulePanel::refresh();
    if (bank != target.getSelected()) selectBand (band);
    display.refresh();
}

void EqPanel::layoutBody (juce::Rectangle<int> b)
{
    auto px = [this] (float x) { return juce::roundToInt (x*z); };
    for (auto* control : { &target, &phase, &os, &bandSel, &slope }) control->setZ (z);
    const int h = slope.preferredHeight();
    auto header = juce::Rectangle<int> (px (127), px (11), b.getRight()-px (135), h);
    const int gap = px (10);
    const int space = header.getWidth()-2*gap;
    target.setBounds (header.removeFromLeft (space*39/100));
    header.removeFromLeft (gap);
    phase.setBounds (header.removeFromLeft (space*34/100));
    header.removeFromLeft (gap);
    os.setBounds (header);

    const int cell = px (78);
    auto right = b.removeFromRight (3*cell);
    b.removeFromRight (gap);
    slope.setBounds (right.removeFromBottom (h).removeFromLeft (2*cell));
    bandSel.setBounds (b.removeFromBottom (h));
    display.setZ (z);
    display.setBounds (b.withTrimmedBottom (px (5)));
    const int mid = right.getCentreY();
    divider = {right.getX()+gap, mid-px (8), right.getWidth()-2*gap, px (16)};
    const float d = juce::jlimit (32.f, 54.f, right.getHeight()/z*0.5f-45.f)*z;
    int i = 0;
    for (auto* k : { &freq, &gain, &q, &hp, &lp, &out })
    {
        k->setGeometry (d, z);
        const auto sz = k->preferredSize();
        k->setBounds (0, 0, sz.x, sz.y);
        k->setCentrePosition (right.getX()+cell*(2*(i%3)+1)/2,
                              mid + (i < 3 ? -1 : 1)*(right.getHeight()/4+px (4)));
        ++i;
    }
}

void EqPanel::paintOverChildren (juce::Graphics& g)
{
    g.setColour (col::line2);
    const int mid = divider.getCentreX(), half = juce::roundToInt (38*z);
    g.drawHorizontalLine (divider.getCentreY(), (float) divider.getX(), (float) (mid-half));
    g.drawHorizontalLine (divider.getCentreY(), (float) (mid+half), (float) divider.getRight());
    g.setColour (col::plum);
    g.setFont (font (10*z, Weight::Black));
    g.drawText ("POST EQ", divider, juce::Justification::centred);
}

// ================================================================ Compressor
CompPanel::CompPanel (juce::AudioProcessorValueTreeState& s, pg::BusComp& compressor)
    : ModulePanel (s, "comp", "Bus Compressor", "LOW BAND ONLY", "comp_on"),
      split (s, "comp_split", "SPLIT", true), thresh (s, "comp_thresh", "THRESH", true), ratio (s, "comp_ratio", "RATIO"),
      makeup (s, "comp_makeup", "MAKEUP"), attack (s, "comp_attack", "ATTACK"), release (s, "comp_release", "RELEASE"),
      sc (s, "comp_sc", "SC HPF"), link (s, "comp_link", "LINK"), scope (compressor)
{
    for (auto* k : { &split, &thresh, &ratio, &makeup, &attack, &release, &sc, &link })
        addBody (*k);
    addBody (scope);
    setHint (scope, "compscope", "LOW BAND");
    addBody (gr);
    setHint (gr, "compgr", "GR");
}

void CompPanel::refresh()
{
    ModulePanel::refresh();
    const auto& src = scope.source;
    const auto pos = src.cursor.load();
    float peak = 0;
    for (unsigned i = 1; i <= 4; ++i)
        peak = std::max (peak, (float) (src.history[(pos + src.size - i) % src.size].load() >> 20) / 10);
    grShown = scope.getAlpha() < 0.5f ? 0 : ballistic (grShown, peak);
    scope.threshold = apvts.getRawParameterValue ("comp_thresh")->load();
    scope.reduction = grShown;
    scope.repaint();
    gr.setValue (grShown / 12.0f);
}

void CompPanel::layoutBody (juce::Rectangle<int> b)
{
    auto m = b.removeFromRight (juce::roundToInt (18.0f * z));
    gr.setBounds (m.withTrimmedTop (juce::roundToInt (4.0f * z)).withTrimmedBottom (juce::roundToInt (4.0f * z)));
    b.removeFromRight (juce::roundToInt (8.0f * z));

    const float d = juce::jlimit (32.f, 48.f, b.getHeight() / z * 0.18f) * z;
    const int row = juce::roundToInt (d + 35*z);
    scope.scale = z;
    scope.setBounds (b.removeFromTop (b.getHeight() - 2*row - juce::roundToInt (5*z)));
    int index = 0;
    for (auto* k : { &split, &thresh, &ratio, &makeup, &attack, &release, &sc, &link })
    {
        k->setGeometry (d, z);
        const auto sz = k->preferredSize();
        k->setBounds (0, 0, sz.x, sz.y);
        k->setCentrePosition (b.getX() + b.getWidth() * (2*(index%4)+1)/8,
                              b.getBottom() - row * (2-index/4) + row/2);
        ++index;
    }
}

void CompPanel::Scope::paint (juce::Graphics& g)
{
    auto box = getLocalBounds().toFloat().reduced (1);
    g.setColour (col::screenTop);
    g.fillRoundedRectangle (box, 8*scale);
    g.setColour (col::line2);
    g.drawRoundedRectangle (box, 8*scale, 1);
    auto area = box.reduced (7*scale, 4*scale);
    auto top = area.removeFromTop (15*scale);
    g.setFont (font (11*scale, Weight::Black));
    auto label = [&] (juce::Colour c, juce::String t, float w) {
        g.setColour (c);
        g.drawText (t, top.removeFromLeft (w*scale), juce::Justification::centredLeft);
    };
    label (col::purple, "IN", 23);
    label (col::hot, "OUT", 34);
    label (col::teal, "THR " + juce::String (threshold, 1), 75);
    g.setColour (col::deep);
    g.drawText ("GR " + juce::String (reduction, 1) + " dB", top, juce::Justification::centredRight);
    const auto y = [&] (float db) { return area.getBottom() - area.getHeight() * (db+60)/72; };
    g.setColour (col::grid);
    for (int db = -48; db <= 0; db += 12)
        g.drawHorizontalLine (juce::roundToInt (y ((float) db)), area.getX(), area.getRight());
    for (int i = 1; i < 6; ++i)
        g.drawVerticalLine ((int) (area.getX()+area.getWidth()*i/6), area.getY(), area.getBottom());
    juce::Path input, output;
    const auto pos = source.cursor.load();
    for (unsigned i = 0; i < source.size; ++i)
    {
        const auto point = source.history[(pos+i)%source.size].load (std::memory_order_relaxed);
        const float x = area.getX() + area.getWidth() * i / (source.size-1);
        auto add = [&] (juce::Path& path, unsigned value) {
            float h = y ((float) (value & 1023) / 10 - 60);
            if (i == 0) path.startNewSubPath (x, h);
            else path.lineTo (x, h);
        };
        add (input, point);
        add (output, point >> 10);
    }
    auto trace = [&] (juce::Path& path, juce::Colour colour) {
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (1.4f*scale));
        path.lineTo (area.getBottomRight());
        path.lineTo (area.getBottomLeft());
        path.closeSubPath();
        g.setColour (colour.withAlpha (0.15f));
        g.fillPath (path);
    };
    trace (input, col::purple);
    trace (output, col::hot);
    g.setColour (col::teal);
    const float dash[] { 4*scale, 3*scale };
    g.drawDashedLine ({area.getX(), y (threshold), area.getRight(), y (threshold)}, dash, 2, 1.2f);
}

// ================================================================ Wider
WiderPanel::WiderPanel (juce::AudioProcessorValueTreeState& s, std::atomic<float>& corr)
    : ModulePanel (s, "wide", "Wider", "", "wide_on"),
      width (s, "wide_width", "WIDTH", true), air (s, "wide_air", "SIDE AIR"), cut (s, "wide_cut", "SIDE CUT"), corrSource (corr)
{
    for (auto* k : { &width, &air, &cut })
        addBody (*k);
    addBody (corrMeter);
    setHint (corrMeter, "corr", "CORR");
}

void WiderPanel::refresh()
{
    ModulePanel::refresh();
    corrMeter.setValue (corrSource.load());
}

void WiderPanel::layoutBody (juce::Rectangle<int> b)
{
    auto m = b.removeFromRight (juce::roundToInt (30.0f * z));
    const int mh = juce::jmin (m.getHeight() - juce::roundToInt (18.0f * z), juce::roundToInt (110.0f * z));
    corrMeter.setBounds (m.getCentreX() - juce::roundToInt (9.0f * z), m.getY() + (m.getHeight() - mh - juce::roundToInt (14.0f * z)) / 2,
                         juce::roundToInt (18.0f * z), mh);
    const float d = 50.0f * z, gap = 10.0f * z;
    const auto rs = rowSize ({ &width, &air, &cut }, d, z, gap);
    layoutRow ({ &width, &air, &cut }, b, b.getY() + (b.getHeight() - rs.y) / 2, d, gap);
}

void WiderPanel::paintOverChildren (juce::Graphics& g)
{
    g.setColour (col::muted);
    g.setFont (font (10.0f * z, Weight::Bold));
    auto r = corrMeter.getBounds().toFloat();
    g.drawText ("CORR", juce::Rectangle<float> (r.getCentreX() - 20.0f * z, r.getBottom() + 2.0f * z, 40.0f * z, 13.0f * z),
                juce::Justification::centred, false);
}

// ================================================================ Mono-Maker
MonoPanel::MonoPanel (juce::AudioProcessorValueTreeState& s)
    : ModulePanel (s, "mono", "Mono-Maker", "", "mono_on"),
      freq (s, "mono_freq", "FREQ", true), width (s, "mono_width", "LOW WIDTH")
{
    addBody (freq);
    addBody (width);
    addBody (display);
}

void MonoPanel::refresh()
{
    ModulePanel::refresh();
    display.setValues (apvts.getRawParameterValue ("mono_freq")->load(), apvts.getRawParameterValue ("mono_width")->load());
}

void MonoPanel::layoutBody (juce::Rectangle<int> b)
{
    const float d = 54.0f * z, gap = 18.0f * z;
    const auto rs = rowSize ({ &freq, &width }, d, z, gap);
    layoutRow ({ &freq, &width }, b, b.getY(), d, gap);
    b.removeFromTop (rs.y + juce::roundToInt (6.0f * z));
    display.setZ (z);
    display.setBounds (b.withHeight (juce::jmin (b.getHeight(), juce::roundToInt (48.0f * z))));
}

// ================================================================ True Pan
PanPanel::PanPanel (juce::AudioProcessorValueTreeState& s)
    : ModulePanel (s, "pan", "True Stereo Pan", "", "pan_on"),
      pan (s, "pan_pan", "PAN"), spread (s, "pan_spread", "SPREAD")
{
    addBody (display);
    addBody (pan);
    addBody (spread);
}

void PanPanel::refresh()
{
    ModulePanel::refresh();
    display.setValues (apvts.getRawParameterValue ("pan_pan")->load(), apvts.getRawParameterValue ("pan_spread")->load());
}

void PanPanel::layoutBody (juce::Rectangle<int> b)
{
    const float d = 50.0f * z, gap = 18.0f * z;
    const auto rs = rowSize ({ &pan, &spread }, d, z, gap);
    layoutRow ({ &pan, &spread }, b, b.getBottom() - rs.y, d, gap);
    b.removeFromBottom (rs.y + juce::roundToInt (6.0f * z));
    display.setZ (z);
    display.setBounds (b);
}

// ================================================================ Lofi
LofiPanel::LofiPanel (juce::AudioProcessorValueTreeState& s)
    : ModulePanel (s, "lofi", "Lofi", "AUTOMATE", "lofi_on"),
      mix (s, "lofi_mix", "MIX"), tone (s, "lofi_tone", "TONE"), bits (s, "lofi_bits", "BITS"), rate (s, "lofi_rate", "RATE"),
      noise (s, "lofi_noise", "NOISE"), wobble (s, "lofi_wobble", "WOBBLE"), drive (s, "lofi_drive", "DRIVE")
{
    addBody (sw);
    swAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "lofi_active", sw);
    sw.onStateChange = [this] { repaint(); };
    setHint (sw, "lofisw", "LOFI");
    for (auto* k : { &mix, &tone, &bits, &rate, &noise, &wobble, &drive })
        addBody (*k);
    addBody (noiseGate);
    noiseGateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "lofi_noise_gate", noiseGate);
    setHint (noiseGate, "noisegate", "NOISE GATE");
}

void LofiPanel::refresh() { ModulePanel::refresh(); }

void LofiPanel::resized()
{
    ModulePanel::resized();
    // NOISE GATE toggle in the header, after the title.
    noiseGate.setZ (z);
    const float titleW = textWidth (font (13.0f * z, Weight::Black).withExtraKerningFactor (0.12f), "LOFI");
    const int h = juce::roundToInt (20.0f * z);
    noiseGate.setBounds (juce::roundToInt (54.0f * z + titleW + 8.0f * z), juce::roundToInt ((9.0f + 14.0f) * z) - h / 2,
                         noiseGate.preferredWidth(), h);
}

void LofiPanel::layoutBody (juce::Rectangle<int> b)
{
    const float d = 42.0f * z, gap = 4.0f * z;
    auto left = b.removeFromLeft (juce::roundToInt (114.0f * z));
    b.removeFromLeft (juce::roundToInt (6.0f * z));

    // Left column: switch, label, mix.
    const int swW = juce::roundToInt (114.0f * z), swH = juce::roundToInt (42.0f * z);
    const auto mixSize = rowSize ({ &mix }, d, z, gap);
    const int colH = swH + juce::roundToInt (18.0f * z) + mixSize.y;
    int y = left.getY() + juce::jmax (0, (left.getHeight() - colH) / 2);
    sw.setBounds (left.getCentreX() - swW / 2, y, swW, swH);
    labelArea = juce::Rectangle<int> (left.getX(), y + swH, left.getWidth(), juce::roundToInt (16.0f * z));
    layoutRow ({ &mix }, left, y + swH + juce::roundToInt (18.0f * z), d, gap);

    // Right: 3 x 2 grid.
    const auto r1 = rowSize ({ &tone, &bits, &rate }, d, z, gap);
    const int total = r1.y * 2 + juce::roundToInt (4.0f * z);
    int yy = b.getY() + juce::jmax (0, (b.getHeight() - total) / 2);
    yy += layoutRow ({ &tone, &bits, &rate }, b, yy, d, gap) + juce::roundToInt (4.0f * z);
    layoutRow ({ &noise, &wobble, &drive }, b, yy, d, gap);
}

void LofiPanel::paintOverChildren (juce::Graphics& g)
{
    g.setColour (col::plum.withAlpha (sw.getAlpha()));
    g.setFont (font (10.0f * z, Weight::Black).withExtraKerningFactor (0.1f));
    g.drawText (sw.getToggleState() ? "LOFI ON" : "LOFI OFF", labelArea, juce::Justification::centred, false);
}

// ================================================================ Limiter
LimiterPanel::LimiterPanel (juce::AudioProcessorValueTreeState& s, pg::Limiter& limiter)
    : ModulePanel (s, "lim", "Bus Limiter", juce::String::fromUTF8 ("SOFT CLIP \xe2\x86\x92 TRUE-PEAK BRICKWALL \xc2\xb7 OVERSAMPLED"), "lim_on"),
      lim (limiter), scope (limiter.scope),
      gain (s, "lim_gain", "GAIN", true), clip (s, "lim_clip", "SOFT CLIP", true), ceiling (s, "lim_ceiling", "CEILING", true),
      release (s, "lim_release", "RELEASE"), adapt (s, "lim_adapt", "ADAPT"), output (s, "lim_out", "OUTPUT")
{
    addBody (scope);
    for (auto* k : { &gain, &clip, &ceiling, &release, &adapt, &output })
        addBody (*k);
    addBody (look);
    addBody (os);
    for (auto* m : { &inL, &inR, &grM, &outL, &outR })
        addBody (*m);
    look.bind (s, "lim_look");
    os.bind (s, "lim_os");
    look.setHints ({ "look0", "look1", "look2" }, "LOOKAHEAD");
    os.setHints ({ "os0", "os1", "os2" }, "OVERSAMPLING");
    setHint (scope, "limscope", "SCOPE");
    for (auto* m : { &inL, &inR, &grM, &outL, &outR })
        setHint (*m, "limmeters", "IN / GR / OUT");
}

void LimiterPanel::refresh()
{
    ModulePanel::refresh();
    scope.setCeilingDb (apvts.getRawParameterValue ("lim_ceiling")->load());
    scope.refresh();

    const float vals[5] = { lim.inPeak[0].exchange (0.0f), lim.inPeak[1].exchange (0.0f), lim.grDb.load(),
                            lim.outPeak[0].exchange (0.0f), lim.outPeak[1].exchange (0.0f) };
    for (int i = 0; i < 5; ++i)
        shown[i] = ballistic (shown[i], vals[i]);
    inL.setValue (levelToMeter (shown[0]));
    inR.setValue (levelToMeter (shown[1]));
    grM.setValue (shown[2] / 12.0f);
    outL.setValue (levelToMeter (shown[3]));
    outR.setValue (levelToMeter (shown[4]));
}

void LimiterPanel::layoutBody (juce::Rectangle<int> b)
{
    // Meters on the right.
    const int mw = juce::roundToInt (16.0f * z), mg = juce::roundToInt (6.0f * z);
    meterArea = b.removeFromRight (mw * 5 + mg * 4);
    auto mcol = meterArea.withTrimmedBottom (juce::roundToInt (16.0f * z)).withTrimmedTop (juce::roundToInt (2.0f * z));
    int mx = mcol.getX();
    for (auto* m : { &inL, &inR, &grM, &outL, &outR })
    {
        m->setBounds (mx, mcol.getY(), mw, mcol.getHeight());
        mx += mw + mg;
    }
    b.removeFromRight (juce::roundToInt (14.0f * z));

    // Lookahead / oversampling column (sized to its content).
    look.setZ (z);
    os.setZ (z);
    const int segW = juce::jmax (look.preferredWidth(), os.preferredWidth());
    auto ctl = b.removeFromRight (segW);
    b.removeFromRight (juce::roundToInt (14.0f * z));
    const int lh = juce::roundToInt (16.0f * z), segH = look.preferredHeight(), g6 = juce::roundToInt (6.0f * z);
    const int ctlH = (lh + segH) * 2 + g6 * 3;
    int y = ctl.getY() + (ctl.getHeight() - ctlH) / 2;
    lookLabel = { ctl.getX(), y, segW, lh };
    y += lh + g6 / 2;
    look.setBounds (ctl.getX(), y, look.preferredWidth(), segH);
    y += segH + g6 * 2;
    osLabel = { ctl.getX(), y, segW, lh };
    y += lh + g6 / 2;
    os.setBounds (ctl.getX(), y, os.preferredWidth(), segH);

    // Knobs: big row, small row.
    const float d1 = 58.0f * z, d2 = 46.0f * z, gap = 12.0f * z;
    const auto r1 = rowSize ({ &gain, &clip, &ceiling }, d1, z, gap);
    const auto r2 = rowSize ({ &release, &adapt, &output }, d2, z, gap);
    auto knobs = b.removeFromRight (juce::jmax (r1.x, r2.x) + juce::roundToInt (8.0f * z));
    b.removeFromRight (juce::roundToInt (14.0f * z));
    const int total = r1.y + r2.y + juce::roundToInt (4.0f * z);
    int ky = knobs.getY() + juce::jmax (0, (knobs.getHeight() - total) / 2);
    ky += layoutRow ({ &gain, &clip, &ceiling }, knobs, ky, d1, gap) + juce::roundToInt (4.0f * z);
    layoutRow ({ &release, &adapt, &output }, knobs, ky, d2, gap);

    scope.setZ (z);
    scope.setBounds (b);
}

void LimiterPanel::paintOverChildren (juce::Graphics& g)
{
    g.setColour (col::plum.withAlpha (look.getAlpha()));
    g.setFont (font (10.0f * z, Weight::Black).withExtraKerningFactor (0.1f));
    g.drawText ("LOOKAHEAD", lookLabel, juce::Justification::centredLeft, false);
    g.drawText ("OVERSAMPLING", osLabel, juce::Justification::centredLeft, false);

    g.setColour (col::muted.withAlpha (look.getAlpha()));
    g.setFont (font (9.0f * z, Weight::Black));
    const int ly = inL.getBottom() + juce::roundToInt (2.0f * z), lh = juce::roundToInt (13.0f * z);
    g.drawText ("IN", juce::Rectangle<int> (inL.getX(), ly, inR.getRight() - inL.getX(), lh), juce::Justification::centred, false);
    g.drawText ("GR", juce::Rectangle<int> (grM.getX() - 6, ly, grM.getWidth() + 12, lh), juce::Justification::centred, false);
    g.drawText ("OUT", juce::Rectangle<int> (outL.getX() - 4, ly, outR.getRight() - outL.getX() + 8, lh), juce::Justification::centred, false);
}
// ================================================================ Auto-Gain
AutoGainPanel::AutoGainPanel (juce::AudioProcessorValueTreeState& s, pg::AutoGain& autoGain)
    : ModulePanel (s, "ag", "Auto-Gain", "MATCH INPUT", "ag_on"), ag (autoGain),
      speed (s, "ag_speed", "SPEED"), range (s, "ag_range", "RANGE"), trim (s, "ag_trim", "TRIM")
{
    addBody (meter);
    for (auto* k : { &speed, &range, &trim })
        addBody (*k);
    addBody (detect);
    addAndMakeVisible (autoButton);
    detect.bind (s, "ag_detect");
    detect.setHints ({ "lufs", "rms" });
    autoButton.setClickingTogglesState (false);
    autoButton.onClick = [this] {
        auto set = [this] (const char* id, float value) {
            auto* p = apvts.getParameter (id);
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        };
        set ("ag_on", 1.0f);
        set ("ag_trim", 0.0f);
        ag.requestMatch();
    };
    setHint (autoButton, "ag_auto", "AUTO");
    setHint (meter, "agmeter", "GAIN");
}

void AutoGainPanel::refresh()
{
    ModulePanel::refresh();
    const bool on = apvts.getRawParameterValue ("ag_on")->load() > 0.5f;
    autoButton.setToggleState (ag.measuring(), juce::dontSendNotification);
    const float g = on ? ag.gainDb.load() : 0.0f;
    const float in = ag.inLevel.load(), out = ag.outLevel.load();
    meter.setValue (g, juce::jmax (6.0f, apvts.getRawParameterValue ("ag_range")->load()));
    if (std::abs (g - shownGain) > 0.05f || std::abs (in - inLvl) > 0.05f || std::abs (out - outLvl) > 0.05f)
    {
        shownGain = g;
        inLvl = in;
        outLvl = out;
        repaint (readArea);
    }
}

void AutoGainPanel::layoutBody (juce::Rectangle<int> b)
{
    detect.setZ (z);
    autoButton.setZ (z);
    const int gap = juce::roundToInt (4*z);
    const int w = b.getWidth()/3;
    auto bottom = b.removeFromBottom (detect.preferredHeight());
    detect.setBounds (bottom.removeFromLeft (w*2).reduced (gap, 0));
    autoButton.setBounds (bottom.reduced (gap, 0));
    b.removeFromBottom (gap);
    const float d = juce::jlimit (30.f, 44.f, b.getHeight()/z-82.f)*z;
    int i = 0;
    for (auto* k : { &speed, &range, &trim })
    {
        k->setGeometry (d, z);
        const auto sz = k->preferredSize();
        k->setBounds (b.getX()+w*i+(w-sz.x)/2, b.getBottom()-sz.y, sz.x, sz.y);
        ++i;
    }
    b.setBottom (speed.getY()-gap);
    meter.setBounds (b.removeFromBottom (juce::roundToInt (12*z)).reduced (gap*3, 0));
    readArea = b;
}

void AutoGainPanel::paintOverChildren (juce::Graphics& g)
{
    const float a = meter.getAlpha();
    auto r = readArea.toFloat();
    const bool on = apvts.getRawParameterValue ("ag_on")->load() > 0.5f;
    const bool lufs = juce::roundToInt (apvts.getRawParameterValue ("ag_detect")->load()) == 0;
    const juce::String minus = juce::String::fromUTF8 ("\xe2\x88\x92");
    auto fmt = [&] (float v) { return (v < -0.05f ? minus : juce::String()) + juce::String (std::abs (v), 1); };

    const float bigH = juce::jmin (18*z, r.getHeight()*0.43f), smallH = bigH*0.61f;
    const float total = bigH * 1.3f + smallH * 1.5f;
    const float y = r.getCentreY() - total * 0.5f;
    g.setColour (col::deep.withAlpha (a));
    g.setFont (font (bigH, Weight::Black));
    const juce::String gainText = on ? ((shownGain > 0.05f ? "+" : "") + fmt (shownGain) + " dB") : juce::String ("OFF");
    g.drawText (gainText, juce::Rectangle<float> (r.getX(), y, r.getWidth(), bigH * 1.3f), juce::Justification::centred, false);
    g.setColour (col::muted.withAlpha (a));
    g.setFont (font (smallH, Weight::Bold));
    const juce::String unit = lufs ? " LUFS" : " dB";
    const juce::String io = (inLvl < -90.0f || ! on) ? juce::String::fromUTF8 ("IN \xe2\x80\x94 \xc2\xb7 OUT \xe2\x80\x94")
                                                    : "IN " + fmt (inLvl) + juce::String::fromUTF8 (" \xc2\xb7 OUT ") + fmt (outLvl) + unit;
    g.drawText (io, juce::Rectangle<float> (r.getX(), y + bigH * 1.3f, r.getWidth(), smallH * 1.5f), juce::Justification::centred, false);
}
} // namespace pg::ui
