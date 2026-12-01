#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <AmplitudeScale.h>

using namespace diffuscore;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinULP; // WithinULP (x, 0) is a bit-exact comparison

TEST_CASE ("Linear: height in proportion to the magnitude, full scale at the edge", "[amplitude-scale]")
{
    const auto linear = [] (float magnitude) { return getHeightFraction (magnitude, AmplitudeScale::linear, DecibelFloor::minus60); };

    CHECK_THAT (linear (0.0f), WithinAbs (0.0, 1e-6));
    CHECK_THAT (linear (0.5f), WithinAbs (0.5, 1e-6));
    CHECK_THAT (linear (1.0f), WithinAbs (1.0, 1e-6));
    CHECK_THAT (linear (2.5f), WithinAbs (1.0, 1e-6)); // above full scale stops at the edge
}

TEST_CASE ("Decibel: height linear in dB, the Decibel floor at the zero line and 0 dBFS at the edge", "[amplitude-scale]")
{
    const auto decibel = [] (float magnitude, DecibelFloor floor = DecibelFloor::minus60)
    { return getHeightFraction (magnitude, AmplitudeScale::decibel, floor); };

    SECTION ("0 dBFS reaches the edge, and above full scale stops there")
    {
        CHECK_THAT (decibel (1.0f), WithinAbs (1.0, 1e-6));
        CHECK_THAT (decibel (4.0f), WithinAbs (1.0, 1e-6));
    }

    SECTION ("The floor is at the zero line, and anything quieter, silence included, is not drawn")
    {
        CHECK_THAT (decibel (0.001f), WithinAbs (0.0, 1e-4)); // −60 dBFS
        CHECK_THAT (decibel (0.0009f), WithinULP (0.0f, 0)); // about −61 dBFS
        CHECK_THAT (decibel (0.0f), WithinULP (0.0f, 0)); // no −inf or NaN
    }

    SECTION ("Halfway in dB between the floor and 0 dBFS reaches half height, for every floor")
    {
        CHECK_THAT (decibel (0.0630957f, DecibelFloor::minus48), WithinAbs (0.5, 1e-4)); // −24 dBFS
        CHECK_THAT (decibel (0.0316228f, DecibelFloor::minus60), WithinAbs (0.5, 1e-4)); // −30 dBFS
        CHECK_THAT (decibel (0.0158489f, DecibelFloor::minus72), WithinAbs (0.5, 1e-4)); // −36 dBFS
        CHECK_THAT (decibel (0.0056234f, DecibelFloor::minus90), WithinAbs (0.5, 1e-4)); // −45 dBFS
    }

    SECTION ("The floor in use decides what is quiet enough to vanish")
    {
        CHECK_THAT (decibel (0.0031623f, DecibelFloor::minus48), WithinULP (0.0f, 0)); // −50 dBFS
        CHECK_THAT (decibel (0.0031623f, DecibelFloor::minus90), WithinAbs (40.0 / 90.0, 1e-4));
    }
}
