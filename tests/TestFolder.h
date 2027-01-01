#pragma once

#include <catch2/catch_test_macros.hpp>

#include <juce_core/juce_core.h>

/** A new, empty folder for one test, deleted with it. Its name is unique, so tests can run in parallel processes. */
struct TestFolder
{
    TestFolder() { REQUIRE (folder.createDirectory()); }
    ~TestFolder() { folder.deleteRecursively(); }

    const juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("diffuscore-test-" + juce::Uuid().toString());
};
