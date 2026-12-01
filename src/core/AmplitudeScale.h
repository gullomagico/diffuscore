#pragma once

namespace diffuscore
{
/** How the Waveform maps amplitude to height (a Preference shared by both modes, ADR-0004). */
enum class AmplitudeScale
{
    /** Height in proportion to amplitude, full scale at the edge. */
    linear,
    /** Height linear in dB, the Decibel floor at the zero line and 0 dBFS at the edge. */
    decibel
};

/** The quietest level the Waveform shows with the Decibel scale: one of these, in dBFS. */
enum class DecibelFloor
{
    minus48 = -48,
    minus60 = -60,
    minus72 = -72,
    minus90 = -90
};

/** Every Decibel floor the performer can choose, from the highest to the lowest. */
constexpr DecibelFloor allDecibelFloors[] { DecibelFloor::minus48, DecibelFloor::minus60, DecibelFloor::minus72, DecibelFloor::minus90 };

/** How much of the height, from the zero line (0) out to the edge (1), a magnitude (|sample|, 0 and up) reaches.
    Above full scale stops at the edge. With Decibel, anything quieter than the floor, silence included, is 0: not drawn. */
float getHeightFraction (float magnitude, AmplitudeScale scale, DecibelFloor floor);
} // namespace diffuscore
