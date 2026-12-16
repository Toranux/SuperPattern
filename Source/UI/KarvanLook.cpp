#include "KarvanLook.h"

namespace sp::ui
{
KarvanLookAndFeel::KarvanLookAndFeel (juce::Colour a) : accent (a)
{
    setColour (juce::TextButton::textColourOffId, col::karvanIvory.withAlpha (0.85f));
    setColour (juce::TextButton::textColourOnId, col::karvanInk);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::ComboBox::backgroundColourId, col::karvanInk);
    setColour (juce::ComboBox::textColourId, col::karvanIvory);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::ComboBox::outlineColourId, col::karvanGold.withAlpha (0.25f));
    setColour (juce::Label::textColourId, col::karvanIvory.withAlpha (0.75f));
    setColour (juce::Slider::textBoxTextColourId, col::karvanIvory);
    setColour (juce::Slider::textBoxBackgroundColourId, col::karvanInk);
    setColour (juce::Slider::textBoxOutlineColourId, col::karvanGold.withAlpha (0.2f));
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::trackColourId, accent.withAlpha (0.8f));
    setColour (juce::Slider::thumbColourId, col::karvanIvory);
    setColour (juce::Slider::backgroundColourId, col::karvanInk);
}

void KarvanLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    // A matt glazed tile: dark when off, the accent when on. No shine, nothing loud.
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool lit = b.getToggleState();
    auto top = lit ? base.brighter (0.08f) : col::karvanTile;
    auto bottom = lit ? base.darker (0.2f) : col::karvanTile.darker (0.25f);
    if (! b.isEnabled())  { top = top.withMultipliedAlpha (0.4f); bottom = bottom.withMultipliedAlpha (0.4f); }
    else if (down)        { std::swap (top, bottom); }
    else if (over)        { top = top.brighter (0.1f); bottom = bottom.brighter (0.08f); }

    g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.12f : 0.04f));
    g.fillRect (r.getX() + 3.0f, r.getY() + 1.0f, r.getWidth() - 6.0f, 1.0f);
    g.setColour (lit ? base.darker (0.5f) : col::karvanGold.withAlpha (0.22f));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
}

void KarvanLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    // A small rosette: the value as an arc in the accent, a ring of inlaid points, a dark dome.
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    auto onCircle = [c] (float a, float rad) { return juce::Point<float> (c.x + rad * std::sin (a), c.y - rad * std::cos (a)); };

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, radius * 0.86f, radius * 0.86f, 0.0f, start, end, true);
    value.addCentredArc (c.x, c.y, radius * 0.86f, radius * 0.86f, 0.0f, start, angle, true);
    g.setColour (col::karvanInk);
    g.strokePath (track, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float inner = radius * 0.64f;
    for (int i = 0; i < 12; ++i)
    {
        const float a = (float) i / 12.0f * juce::MathConstants<float>::twoPi;
        juce::Path tri;
        tri.addTriangle (onCircle (a, inner), onCircle (a - 0.22f, inner * 0.74f), onCircle (a + 0.22f, inner * 0.74f));
        g.setColour ((i % 2) == 0 ? col::karvanIvory.withAlpha (0.35f) : col::karvanGold.withAlpha (0.45f));
        g.fillPath (tri);
    }
    const auto dome = juce::Rectangle<float> (inner * 1.42f, inner * 1.42f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (col::karvanTile.brighter (0.15f), dome.getX(), dome.getY(),
                                             col::karvanInk, dome.getRight(), dome.getBottom(), false));
    g.fillEllipse (dome);
    g.setColour (col::karvanGold.withAlpha (0.35f));
    g.drawEllipse (dome, 1.0f);
    g.setColour (col::karvanIvory.withAlpha (0.9f));
    g.drawLine ({ onCircle (angle, inner * 0.1f), onCircle (angle, inner * 0.66f) }, 2.0f);
}

//==============================================================================
KarvanStyleBrowser::KarvanStyleBrowser (juce::Component& o, juce::Colour a, std::function<void (int)> onPick)
    : owner (o), accent (a), pick (std::move (onPick))
{
    using namespace karvan;
    for (int r = 0; r < kNumRegions; ++r)
    {
        auto b = std::make_unique<juce::TextButton> (kRegions[r].name);
        b->setTooltip (kRegions[r].help);
        b->onClick = [this, r] { region = r; group = 0; rebuild(); show (style, lastPattern); };
        owner.addAndMakeVisible (*b);
        regionBtns.push_back (std::move (b));
    }
    info.setJustificationType (juce::Justification::topLeft);
    info.setFont (juce::FontOptions (11.5f));
    info.setColour (juce::Label::textColourId, col::karvanIvory.withAlpha (0.8f));
    info.setMinimumHorizontalScale (1.0f);
    owner.addAndMakeVisible (info);
}

void KarvanStyleBrowser::rebuild()
{
    using namespace karvan;
    const int key = region * kMaxRegionGroups + group;
    if (key == builtFor) return;
    builtFor = key;

    groupBtns.clear();
    styleBtns.clear();
    const auto& reg = kRegions[region];
    for (int g = 0; g < kMaxRegionGroups && reg.groups[g] != nullptr && reg.groups[g][0] != 0; ++g)
    {
        auto b = std::make_unique<juce::TextButton> (reg.groups[g]);
        b->setColour (juce::TextButton::buttonOnColourId, col::karvanGold);
        b->onClick = [this, g] { group = g; rebuild(); show (style, lastPattern); };
        owner.addAndMakeVisible (*b);
        groupBtns.push_back (std::move (b));
    }
    for (int s = 0; s < kNumStyles; ++s)
    {
        if (kStyles[s].region != region || kStyles[s].group != group) continue;
        auto b = std::make_unique<juce::TextButton> (kStyles[s].name);
        b->setTooltip (juce::String (kStyles[s].meter) + ":  " + kStyles[s].help);
        b->getProperties().set ("style", s);
        b->setColour (juce::TextButton::buttonOnColourId, accent);
        b->onClick = [this, s] { if (pick) pick (s); };
        owner.addAndMakeVisible (*b);
        styleBtns.push_back (std::move (b));
    }
    layoutStyles (stylesArea);
}

void KarvanStyleBrowser::show (int chosen, int pattern)
{
    using namespace karvan;
    style = juce::jlimit (0, kNumStyles - 1, chosen);
    if (pattern != lastPattern)
    {
        lastPattern = pattern;
        region = kStyles[style].region;
        group = kStyles[style].group;
    }
    rebuild();
    for (int r = 0; r < (int) regionBtns.size(); ++r)
        regionBtns[(size_t) r]->setToggleState (r == region, juce::dontSendNotification);
    for (int g = 0; g < (int) groupBtns.size(); ++g)
        groupBtns[(size_t) g]->setToggleState (g == group, juce::dontSendNotification);
    for (auto& b : styleBtns)
        b->setToggleState ((int) b->getProperties()["style"] == style, juce::dontSendNotification);
    info.setText (describe ? describe (style) : juce::String (kStyles[style].name), juce::dontSendNotification);
}

void KarvanStyleBrowser::layoutRegions (juce::Rectangle<int> area)
{
    const int columns = 4;
    const int w = (area.getWidth() - 4 * (columns - 1)) / columns;
    for (int r = 0; r < (int) regionBtns.size(); ++r)
        regionBtns[(size_t) r]->setBounds (area.getX() + (r % columns) * (w + 4), area.getY() + (r / columns) * 32, w, 28);
}

void KarvanStyleBrowser::layoutStyles (juce::Rectangle<int> st)
{
    stylesArea = st;
    if (st.isEmpty()) return;
    info.setBounds (st.removeFromRight (juce::jmin (330, st.getWidth() / 3)));
    st.removeFromRight (10);
    const int ng = juce::jmax (1, (int) groupBtns.size());
    const int gw = juce::jmin (140, (st.getWidth() - 4 * (ng - 1)) / ng);
    for (int i = 0; i < (int) groupBtns.size(); ++i)
        groupBtns[(size_t) i]->setBounds (st.getX() + i * (gw + 4), st.getY(), gw, 22);
    const int ns = (int) styleBtns.size();
    const int perRow = juce::jmax (1, juce::jmin (ns, 8));
    const int sw = juce::jmin (140, (st.getWidth() - 4 * (perRow - 1)) / perRow);
    for (int i = 0; i < ns; ++i)
        styleBtns[(size_t) i]->setBounds (st.getX() + (i % perRow) * (sw + 4), st.getY() + 27 + (i / perRow) * 26, sw, 24);
}

namespace karvanlook
{
juce::Path boteh (juce::Rectangle<float> r)
{
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    juce::Path p;
    p.startNewSubPath (x + 0.62f * w, y);
    p.cubicTo (x + 1.05f * w, y + 0.3f * h, x + 1.0f * w, y + 0.95f * h, x + 0.5f * w, y + h);
    p.cubicTo (x + 0.05f * w, y + h, x - 0.05f * w, y + 0.5f * h, x + 0.38f * w, y + 0.42f * h);
    p.cubicTo (x + 0.62f * w, y + 0.36f * h, x + 0.58f * w, y + 0.14f * h, x + 0.62f * w, y);
    p.closeSubPath();
    return p;
}

void paintBox (juce::Graphics& g, const inset::Box& b, juce::Colour accent)
{
    const auto r = b.bounds.toFloat();
    g.setColour (col::karvanPanel.withAlpha (0.7f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (col::karvanGold.withAlpha (0.28f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);

    auto title = b.bounds.withHeight (inset::titleHeight + 2).reduced (8, 0).toFloat();
    g.setColour (accent.withAlpha (0.85f));
    g.fillPath (boteh (title.removeFromLeft (6.0f).withSizeKeepingCentre (6.0f, 8.0f).translated (0.0f, 1.0f)));
    title.removeFromLeft (5.0f);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (col::karvanIvory.withAlpha (0.65f));
    g.drawText (b.title, title.translated (0.0f, 1.0f), juce::Justification::centredLeft, false);
}

namespace
{
    /** An eslimi spiral: the tendril curls in from `from`, turning `dir` (+1 / -1). */
    void spiral (juce::Path& p, juce::Point<float> from, float radius, float startAngle, float dir)
    {
        p.startNewSubPath (from);
        constexpr int steps = 28;
        for (int i = 1; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const float a = startAngle + dir * t * 4.2f;
            const float rad = radius * (1.0f - 0.75f * t);
            const auto centre = from + juce::Point<float> (radius * std::cos (startAngle + juce::MathConstants<float>::pi),
                                                           radius * std::sin (startAngle + juce::MathConstants<float>::pi));
            p.lineTo (centre + juce::Point<float> (rad * std::cos (a), rad * std::sin (a)));
        }
    }

    /** A khatai flower: five petals around a small heart. */
    void flower (juce::Graphics& g, juce::Point<float> c, float r)
    {
        for (int i = 0; i < 5; ++i)
        {
            const float a = (float) i / 5.0f * juce::MathConstants<float>::twoPi;
            juce::Path petal;
            petal.addEllipse (-r * 0.28f, -r, r * 0.56f, r);
            petal.applyTransform (juce::AffineTransform::rotation (a).translated (c));
            g.fillPath (petal);
        }
    }
}

juce::Image makeBackdrop (int width, int height, juce::Colour accent)
{
    juce::Image img (juce::Image::ARGB, juce::jmax (1, width), juce::jmax (1, height), true);
    juce::Graphics g (img);
    const auto all = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (6.0f, 3.0f);

    g.setGradientFill (juce::ColourGradient (col::karvanBg.brighter (0.06f), 0.0f, all.getY(), col::karvanBg, 0.0f, all.getBottom(), false));
    g.fillRoundedRectangle (all, 7.0f);

    // Naghsh-o-negar: rows of scrolling vines (eslimi) with curled tendrils, leaves and khatai flowers,
    // painted so faintly that they are felt more than seen.
    g.saveState();
    g.reduceClipRegion (all.reduced (2.0f).toNearestInt());
    const float period = 96.0f, amp = 9.0f, rowGap = 52.0f;
    int row = 0;
    for (float y = all.getY() + 20.0f; y < all.getBottom() + rowGap; y += rowGap, ++row)
    {
        const float shift = (row % 2) == 1 ? period * 0.5f : 0.0f;
        juce::Path vine;
        for (float x = all.getX() - period; x <= all.getRight() + period; x += 3.0f)
        {
            const float yy = y + amp * std::sin ((x + shift) / period * juce::MathConstants<float>::twoPi);
            if (x <= all.getX() - period) vine.startNewSubPath (x, yy);
            else                          vine.lineTo (x, yy);
        }
        g.setColour (col::karvanGold.withAlpha (0.11f));
        g.strokePath (vine, juce::PathStrokeType (1.2f));

        for (float x = all.getX() - period - shift; x <= all.getRight() + period; x += period)
        {
            // A tendril curls off each crest and each trough; a leaf and a flower between them.
            const float crestX = x + period * 0.25f, troughX = x + period * 0.75f;
            juce::Path tendrils;
            spiral (tendrils, { crestX, y - amp }, 11.0f, -juce::MathConstants<float>::halfPi, 1.0f);
            spiral (tendrils, { troughX, y + amp }, 11.0f, juce::MathConstants<float>::halfPi, 1.0f);
            g.setColour (col::karvanGold.withAlpha (0.1f));
            g.strokePath (tendrils, juce::PathStrokeType (1.0f));
            g.setColour (accent.withAlpha (0.09f));
            g.fillPath (boteh ({ x + period * 0.45f, y - 4.0f, 7.0f, 10.0f }));
            g.setColour (col::karvanGold.withAlpha (0.09f));
            flower (g, { x + period * 0.98f, y + amp + 12.0f }, 4.5f);
        }
    }
    g.restoreState();

    // A thin gilded frame, two lines, and small lozenges at the corners.
    g.setColour (col::karvanGold.withAlpha (0.35f));
    g.drawRoundedRectangle (all.reduced (0.5f), 7.0f, 1.0f);
    g.setColour (col::karvanGold.withAlpha (0.15f));
    g.drawRoundedRectangle (all.reduced (3.5f), 5.0f, 1.0f);
    for (auto corner : { all.getTopLeft(), all.getTopRight(), all.getBottomLeft(), all.getBottomRight() })
    {
        const auto c = corner + juce::Point<float> (corner.x < all.getCentreX() ? 9.0f : -9.0f, corner.y < all.getCentreY() ? 9.0f : -9.0f);
        juce::Path p;
        p.addQuadrilateral (c.x, c.y - 3.5f, c.x + 3.5f, c.y, c.x, c.y + 3.5f, c.x - 3.5f, c.y);
        g.setColour (accent.withAlpha (0.4f));
        g.fillPath (p);
    }
    return img;
}
} // namespace karvanlook
} // namespace sp::ui
