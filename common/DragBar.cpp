#include "DragBar.h"
#include "BinaryData.h"
#include "StationNative.h"

namespace mind
{
const juce::StringArray& DragBar::audioExtensions()
{
    static const juce::StringArray e { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg", ".m4a", ".caf" };
    return e;
}

void DragBar::paint (juce::Graphics& g)
{
    // skin STATION: hueco discontinuo con tinte índigo (ver common/station/StationNative.h)
    station::paintDragBar (g, getLocalBounds().toFloat().reduced (0.0f, 2.0f), light, enabled, hover, dropHover, dropHover ? dropLabel : label, font);
}

void DragBar::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4) return;
    dragging = true;
    auto f = makeFile ? makeFile() : juce::File();
    if (! f.existsAsFile()) return;
    lastFile = f;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

void DragBar::mouseDoubleClick (const juce::MouseEvent&)
{
    if (lastFile.existsAsFile()) lastFile.revealToUser();
}

bool DragBar::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) for (auto& e : audioExtensions()) if (f.endsWithIgnoreCase (e)) return true;
    return false;
}

void DragBar::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false; repaint();
    if (! files.isEmpty() && onDrop) onDrop (juce::File (files[0]));
}
}
