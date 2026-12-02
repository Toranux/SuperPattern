#include "Theme.h"

namespace sp::ui
{
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::TextButton::buttonColourId, col::panelHi);
    setColour (juce::TextButton::buttonOnColourId, col::accent);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::bg);
    setColour (juce::ToggleButton::textColourId, col::text);
    setColour (juce::ToggleButton::tickColourId, col::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, col::dim);
    setColour (juce::Label::textColourId, col::dim);
    setColour (juce::Label::textWhenEditingColourId, col::text);
    setColour (juce::Label::backgroundWhenEditingColourId, col::panelHi);
    setColour (juce::Label::outlineWhenEditingColourId, col::accent);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::highlightColourId, col::accent.withAlpha (0.4f));
    setColour (juce::ComboBox::backgroundColourId, col::panelHi);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, col::accent);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, col::bg);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxBackgroundColourId, col::panelHi);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, col::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, col::stepOff);
    setColour (juce::Slider::thumbColourId, col::accent);
    setColour (juce::Slider::trackColourId, col::accent);
    setColour (juce::Slider::backgroundColourId, col::stepOff);
    setColour (juce::ScrollBar::thumbColourId, col::panelHi);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto c = base;
    if (! b.isEnabled()) c = c.withMultipliedAlpha (0.35f);
    else if (down)       c = c.brighter (0.2f);
    else if (over)       c = c.brighter (0.08f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 4.0f);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, radius - 2, radius - 2, 0, start, end, true);
    value.addCentredArc (c.x, c.y, radius - 2, radius - 2, 0, start, angle, true);
    g.setColour (col::stepOff);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::accent);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::panelHi);
    g.fillEllipse (juce::Rectangle<float> (radius * 1.2f, radius * 1.2f).withCentre (c));
    juce::Point<float> tip (c.x + (radius * 0.55f) * std::sin (angle), c.y - (radius * 0.55f) * std::cos (angle));
    g.setColour (col::text);
    g.drawLine ({ c, tip }, 2.0f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::Font (juce::FontOptions (juce::jmin (13.0f, h * 0.55f), juce::Font::bold));
}

void styleLabel (juce::Label& l, const juce::String& t)
{
    l.setText (t, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    l.setColour (juce::Label::textColourId, col::dim);
}

void styleKnob (juce::Slider& s, double lo, double hi, double step, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    s.setRange (lo, hi, step);
    s.setTextValueSuffix (suffix);
}

juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
//==============================================================================
namespace group
{
juce::Rectangle<int> take (juce::Rectangle<int>& row, int innerWidth, const juce::String& title,
                           std::vector<Box>& out, bool fromRight, int gap)
{
    const int w = juce::jmin (row.getWidth(), innerWidth + 2 * pad);
    auto box = fromRight ? row.removeFromRight (w) : row.removeFromLeft (w);
    if (fromRight) row.removeFromRight (gap);
    else           row.removeFromLeft (gap);
    out.push_back ({ box, title });
    return box.withTrimmedTop (titleHeight + 1).reduced (pad, 0).withTrimmedBottom (pad);
}

void paint (juce::Graphics& g, const std::vector<Box>& boxes)
{
    for (const auto& b : boxes)
    {
        const auto r = b.bounds.toFloat();
        g.setColour (col::panel);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (col::panelHi);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (b.title, b.bounds.withHeight (titleHeight + 2).withTrimmedLeft (pad + 2).withTrimmedTop (1),
                    juce::Justification::centredLeft, false);
    }
}
} // namespace group

//==============================================================================
namespace inset
{
juce::Rectangle<int> content (juce::Rectangle<int> box)
{
    return box.withTrimmedTop (titleHeight + 1).reduced (pad, 0).withTrimmedBottom (pad);
}

void paint (juce::Graphics& g, const std::vector<Box>& boxes, juce::Colour accent)
{
    for (const auto& b : boxes)
    {
        const auto r = b.bounds.toFloat();
        g.setColour (juce::Colour (0xff16181e));
        g.fillRoundedRectangle (r, 5.0f);
        // Recessed: a shadow along the top inside, a faint light edge along the bottom.
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (r.getX() + 4.0f, r.getY() + 1.0f, r.getWidth() - 8.0f, 2.0f);
        g.setColour (col::panelHi);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (r.getX() + 5.0f, r.getBottom() - 1.0f, r.getWidth() - 10.0f, 1.0f);

        const auto title = b.bounds.withHeight (titleHeight + 2).withTrimmedLeft (pad + 1).withTrimmedTop (1);
        g.setColour (accent);
        g.fillEllipse ((float) title.getX(), (float) title.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setColour (col::text.withAlpha (0.75f));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (b.title, title.withTrimmedLeft (9), juce::Justification::centredLeft, false);
    }
}
} // namespace inset
} // namespace sp::ui
