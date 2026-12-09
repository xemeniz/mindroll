#pragma once
// STATION · piezas nativas comunes: el mismo fondo que la web (detrás de la barra de arrastre),
// la barra de arrastre con la skin STATION y los dos ajustes globales del fondo.
// Incluir DESPUÉS de BinaryData.h (usa ui/station-bg.jpg y ui/station-bg-light.jpg).
#include <juce_gui_extra/juce_gui_extra.h>
#include <optional>

namespace station
{
// La web pide /station-bg.jpg y /station-bg-light.jpg: se sirven desde BinaryData.
inline std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& path)
{
    const char* d = nullptr; int n = 0;
    if (path == "/station-bg.jpg")            { d = BinaryData::stationbg_jpg;      n = BinaryData::stationbg_jpgSize; }
    else if (path == "/station-bg-light.jpg") { d = BinaryData::stationbglight_jpg; n = BinaryData::stationbglight_jpgSize; }
    if (d == nullptr) return std::nullopt;
    const auto* b = reinterpret_cast<const std::byte*> (d);
    return juce::WebBrowserComponent::Resource { std::vector<std::byte> (b, b + n), "image/jpeg" };
}

// Fondo: la imagen escalada al ancho y pegada arriba, igual que hace la web (100vw auto, 0 0).
inline void paintBackground (juce::Graphics& g, juce::Rectangle<int> r, bool light)
{
    static const juce::Image dark = juce::ImageCache::getFromMemory (BinaryData::stationbg_jpg, BinaryData::stationbg_jpgSize);
    static const juce::Image lite = juce::ImageCache::getFromMemory (BinaryData::stationbglight_jpg, BinaryData::stationbglight_jpgSize);
    const auto& img = light ? lite : dark;
    g.fillAll (light ? juce::Colour (0xfff1edf6) : juce::Colour (0xff121014));
    if (! img.isValid()) return;
    const float w = (float) r.getWidth(), h = w * (float) img.getHeight() / (float) img.getWidth();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (img, juce::Rectangle<float> ((float) r.getX(), (float) r.getY(), w, h), juce::RectanglePlacement::stretchToFit);
}

// Barra de arrastre: hueco con línea discontinua fina, tinte índigo, flecha de descarga y texto en blanco roto.
inline void paintDragBar (juce::Graphics& g, juce::Rectangle<float> r, bool light, bool enabled, bool hover, bool dropHover,
                          const juce::String& text, juce::Typeface::Ptr font = nullptr)
{
    const float alpha = (enabled || dropHover) ? 1.0f : 0.45f;
    const auto ink  = light ? juce::Colour (0xff121015) : juce::Colour (0xffd6d0e6);
    const auto fill = light ? juce::Colour (0xff121015).withAlpha (hover || dropHover ? 0.07f : 0.04f)
                            : juce::Colour (0xff4b39e6).withAlpha (hover || dropHover ? 0.18f : 0.10f);
    const auto line = light ? juce::Colour (0xff121015).withAlpha (0.22f) : juce::Colour (0xffede9f2).withAlpha (dropHover ? 0.5f : 0.18f);
    juce::Graphics::ScopedSaveState ss (g);
    g.setOpacity (alpha);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 10.0f);
    juce::Path outline; outline.addRoundedRectangle (r.reduced (0.5f), 10.0f);
    juce::Path dashed; const float dl[] = { 4.0f, 4.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dl, 2);
    g.setColour (line); g.fillPath (dashed);

    juce::Font f = font != nullptr ? juce::Font (juce::FontOptions (font).withHeight (13.5f)) : juce::Font (juce::FontOptions (13.5f, juce::Font::bold));
    g.setFont (f);
    const float tw = juce::GlyphArrangement::getStringWidth (f, text);
    const auto c = r.getCentre();
    const float ix = c.x - (tw + 24.0f) * 0.5f;
    g.setColour (ink);
    juce::Path p;   // flecha de descarga (estilo lucide)
    p.startNewSubPath (ix + 8.0f, c.y - 7.0f); p.lineTo (ix + 8.0f, c.y + 3.0f);
    p.startNewSubPath (ix + 4.0f, c.y - 1.0f); p.lineTo (ix + 8.0f, c.y + 3.0f); p.lineTo (ix + 12.0f, c.y - 1.0f);
    p.startNewSubPath (ix + 2.0f, c.y + 7.0f); p.lineTo (ix + 14.0f, c.y + 7.0f);
    g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawText (text, juce::Rectangle<float> (ix + 24.0f, r.getY(), tw + 4.0f, r.getHeight()), juce::Justification::centredLeft);
}
}
