#pragma once

#include "Layout.h"

#include <juce_core/juce_core.h>

#include <memory>

namespace diffuscore
{
/** The Layout as an XML element, as project files and the settings hold it:

        <Layout amplitudeScale="linear" decibelFloor="-60" frequencyScale="mel">
          <Lane heightShare="1">
            <Layer kind="waveform" top="0" height="1" opacity="1" colours="ff5ec8f0 fff0a35e"/>
          </Lane>
          <Lane heightShare="3">
            <Layer kind="spectrogram" top="0" height="1" opacity="1"/>
          </Lane>
        </Layout>

    The Lanes top to bottom, each one's Layers in drawing order; a Layer's place in shares of its Lane's height, its
    colours as 8 hex digits (AARRGGBB) each, as many as its kind has (none for the Spectrogram). */
std::unique_ptr<juce::XmlElement> layoutToXml (const Layout& layout);

/** The Layout this element describes, as layoutToXml() writes it, using the factory default for anything missing or
    not valid: a missing or unknown scale, a Lane's height share, a Layer's place (then at the Lane's full height), its
    opacity (then opaque) or its colours (then its default ones). A Layer of an unknown kind, or of a kind already in its
    Lane, is left out; elements and attributes not known are ignored. Lanes that still break a rule of every Layout
    (none, or no Layer in any) give the factory default Lanes, with the scales read. */
Layout layoutFromXml (const juce::XmlElement& element);
} // namespace diffuscore
