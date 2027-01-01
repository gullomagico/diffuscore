#include "TestFolder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <ProjectFolder.h>

#include <algorithm>
#include <filesystem>

using namespace diffuscore;
using Catch::Matchers::ContainsSubstring;

namespace
{
/** A file of these bytes, standing in for an original audio file: copies must keep its bytes as they are. */
juce::File writeOriginal (const juce::File& file, const juce::MemoryBlock& bytes)
{
    REQUIRE (file.getParentDirectory().createDirectory());
    REQUIRE (file.replaceWithData (bytes.getData(), bytes.getSize()));
    return file;
}

constexpr juce::int64 plentyOfDisk = 1LL << 40;

juce::MemoryBlock someBytes (size_t size)
{
    juce::MemoryBlock bytes (size);

    for (size_t i = 0; i < size; ++i)
        bytes[i] = (char) ((i * 7919 + 13) & 0xff);

    return bytes;
}

juce::MemoryBlock readBytes (const juce::File& file)
{
    juce::MemoryBlock bytes;
    REQUIRE (file.loadFileAsData (bytes));
    return bytes;
}

/** The names of the files in the Project's Sources folder, sorted. */
juce::StringArray sourceFileNames (const Project& project)
{
    juce::StringArray names;

    for (const auto& file : project.getSourcesFolder().findChildFiles (juce::File::findFiles, false))
        names.add (file.getFileName());

    names.sort (false);
    return names;
}

Project createIn (const juce::File& folder)
{
    auto result = createProject (folder);
    REQUIRE (result.project.has_value());
    return *result.project;
}

/** A Project holding a copy of piece.wav, with a Score on it, saved. */
Project makeSavedProject (const juce::File& folder, const juce::File& original)
{
    auto project = createIn (folder);
    const auto copy = bringSourceIntoProject (original, project, plentyOfDisk);
    REQUIRE (copy.file.existsAsFile());
    project = withSourceAdded (project, { copy.file.getFileName(), { 2, 1000, 48000.0 } },
                               Layout::getDefault().withFrequencyScale (FrequencyScale::linear));
    REQUIRE (writeProject (project).wasOk());
    return project;
}
} // namespace

TEST_CASE ("A new Project is a folder of its name holding an empty project file of the same name", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));

    CHECK (project.getName() == "My Piece");
    CHECK (project.file == test.folder.getChildFile ("My Piece").getChildFile ("My Piece.diffuscore"));
    CHECK (project.file.existsAsFile());
    CHECK (project.sources.empty());
    CHECK (project.scores.empty());

    const auto reopened = readProject (project.file);
    REQUIRE (reopened.project.has_value());
    CHECK (*reopened.project == project);
}

TEST_CASE ("A new Project is refused where something of its name already is", "[project]")
{
    TestFolder test;
    const auto existing = test.folder.getChildFile ("My Piece");
    REQUIRE (existing.createDirectory());

    const auto result = createProject (existing);
    CHECK_FALSE (result.project.has_value());
    CHECK_THAT (result.refusal.toStdString(), ContainsSubstring ("already exists"));
}

TEST_CASE ("Saving and reopening a Project preserves the exact times of point and interval Signs", "[project]")
{
    TestFolder test;
    const auto file = test.folder.getChildFile ("Piece.diffuscore");
    REQUIRE (file.replaceWithText (R"(<DiffuScoreProject formatVersion="3">
        <Sources><Source path="Sources/piece.wav" channels="2" sampleRate="48000" lengthInFrames="1440000"/></Sources>
        <Scores><Score source="Sources/piece.wav"><Signs>
            <TextSign lane="0" start="1.123456789012345" heightShare="0.5">Point</TextSign>
            <TextSign lane="1" start="2.123456789012345" end="19.987654321098766" heightShare="0.5">Interval</TextSign>
        </Signs></Score></Scores>
    </DiffuScoreProject>)"));

    const auto opened = readProject (file);
    REQUIRE (opened.project.has_value());
    REQUIRE (writeProject (*opened.project).wasOk());
    const auto reopened = readProject (file);
    REQUIRE (reopened.project.has_value());
    CHECK (*reopened.project == *opened.project);

    const auto& signs = reopened.project->scores.at (0).content.signs;
    REQUIRE (signs.size() == 2);
    CHECK (signs[0].timing == SignTiming { 1.123456789012345 });
    CHECK (signs[1].timing == SignTiming { 2.123456789012345, 19.987654321098766 });
}

TEST_CASE ("Saving and reopening a Project preserves point and timed shapes alongside Text Signs", "[project]")
{
    TestFolder test;
    const auto file = test.folder.getChildFile ("Shapes.diffuscore");
    REQUIRE (file.replaceWithText (R"(<DiffuScoreProject formatVersion="4">
        <Sources><Source path="Sources/piece.wav" channels="2" sampleRate="48000" lengthInFrames="1440000"/></Sources>
        <Scores><Score source="Sources/piece.wav"><Signs>
            <ShapeSign form="line" lane="0" start="3.125" heightShare="0.75" colour="ffff0000" strokePercent="2" slopePercent="-25"/>
            <TextSign lane="0" start="4" heightShare="0.5">Fade</TextSign>
            <ShapeSign form="arrow" lane="1" start="5.125" end="12.75" heightShare="0.25" colour="ff00ff00" strokePercent="4" slopePercent="30" arrowhead="start"/>
            <ShapeSign form="rectangle" lane="1" start="16.25" end="19.125" heightShare="0.875" colour="ff0000ff" strokePercent="3" heightPercent="45"/>
            <ShapeSign form="ellipse" lane="0" start="22.5" heightShare="0.125" colour="ff00ffff" strokePercent="1" heightPercent="20"/>
        </Signs></Score></Scores>
    </DiffuScoreProject>)"));

    const auto opened = readProject (file);
    REQUIRE (opened.project.has_value());
    REQUIRE (writeProject (*opened.project).wasOk());
    const auto reopened = readProject (file);
    REQUIRE (reopened.project.has_value());
    CHECK (*reopened.project == *opened.project);
    const auto xml = juce::parseXML (file);
    REQUIRE (xml != nullptr);
    CHECK (xml->getIntAttribute ("formatVersion") == 4);

    const auto& signs = reopened.project->scores.at (0).content.signs;
    const std::vector<Sign> expected {
        { 0, { 3.125 }, 0.75, 0xffff0000, ShapeSign { ShapeSign::Form::line, 2, 20, -25 } },
        { 0, { 4.0 }, 0.5, 0xffffffff, TextSign { "Fade" } },
        { 1, { 5.125, 12.75 }, 0.25, 0xff00ff00, ShapeSign { ShapeSign::Form::arrow, 4, 20, 30, SignTiming::Endpoint::start } },
        { 1, { 16.25, 19.125 }, 0.875, 0xff0000ff, ShapeSign { ShapeSign::Form::rectangle, 3, 45 } },
        { 0, { 22.5 }, 0.125, 0xff00ffff, ShapeSign { ShapeSign::Form::ellipse, 1, 20 } },
    };
    CHECK (signs == expected);
}

TEST_CASE ("A Source added to a Project is a byte-for-byte copy of the original file, under its name, in Sources", "[project]")
{
    TestFolder test;
    const auto bytes = someBytes (3 * 1024 * 1024 + 17); // more than one chunk
    const auto original = writeOriginal (test.folder.getChildFile ("elsewhere").getChildFile ("piece.flac"), bytes);
    const auto project = createIn (test.folder.getChildFile ("My Piece"));

    auto progressReports = 0;
    const auto result = bringSourceIntoProject (original, project, plentyOfDisk, [&] (double) { ++progressReports; return true; });

    CHECK (result.refusal.isEmpty());
    CHECK (result.file == test.folder.getChildFile ("My Piece/Sources/piece.flac"));
    CHECK (readBytes (result.file) == bytes);
    CHECK (original.existsAsFile());
    CHECK (progressReports > 0);
}

TEST_CASE ("A Source whose name is taken in Sources gets a suffix, leaving the file there as it was", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto first = writeOriginal (test.folder.getChildFile ("a/piece.wav"), someBytes (10));
    const auto second = writeOriginal (test.folder.getChildFile ("b/piece.wav"), someBytes (20));

    const auto firstCopy = bringSourceIntoProject (first, project, plentyOfDisk);
    const auto secondCopy = bringSourceIntoProject (second, project, plentyOfDisk);

    CHECK (firstCopy.file.getFileName() == "piece.wav");
    CHECK (secondCopy.file.getFileName() == "piece (2).wav");
    CHECK (readBytes (firstCopy.file) == someBytes (10));
    CHECK (readBytes (secondCopy.file) == someBytes (20));
}

TEST_CASE ("A copy of a Source stopped while under way leaves nothing behind", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto original = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (3 * 1024 * 1024));

    const auto result = bringSourceIntoProject (original, project, plentyOfDisk, [] (double) { return false; });

    CHECK (result.cancelled);
    CHECK_FALSE (test.folder.getChildFile ("My Piece/Sources/piece.wav").exists());
}

TEST_CASE ("An audio file chosen in the Project's own Sources folder is used as it is, without comparing or copying", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    writeOriginal (project.getSourcesFolder().getChildFile ("a.wav"), someBytes (100));
    const auto chosen = writeOriginal (project.getSourcesFolder().getChildFile ("b.wav"), someBytes (100));

    auto progressReports = 0;
    const auto result = bringSourceIntoProject (chosen, project, 0, [&] (double) { ++progressReports; return true; });

    CHECK (result.file == chosen);
    CHECK_FALSE (result.isNewCopy);
    CHECK (progressReports == 0);
    CHECK (sourceFileNames (project) == juce::StringArray { "a.wav", "b.wav" });
}

TEST_CASE ("A file identical to one in Sources under another name reuses that file and its name, needing no free disk space", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto bytes = someBytes (3 * 1024 * 1024 + 17);
    const auto existing = writeOriginal (project.getSourcesFolder().getChildFile ("piece.wav"), bytes);
    const auto chosen = writeOriginal (test.folder.getChildFile ("renamed.wav"), bytes);

    const auto result = bringSourceIntoProject (chosen, project, 0);

    CHECK (result.refusal.isEmpty());
    CHECK (result.file == existing);
    CHECK_FALSE (result.isNewCopy);
    CHECK (sourceFileNames (project) == juce::StringArray { "piece.wav" });
    CHECK (readBytes (existing) == bytes);
}

TEST_CASE ("Of several identical files in Sources, the one with the chosen file's name is reused", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));

    for (const auto* name : { "a.wav", "piece.wav", "z.wav" })
        writeOriginal (project.getSourcesFolder().getChildFile (name), someBytes (100));

    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));
    CHECK (bringSourceIntoProject (chosen, project, plentyOfDisk).file.getFileName() == "piece.wav");
}

TEST_CASE ("A file that differs from one of the same name and size in Sources is copied with a suffix, its progress never going back", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto bytes = someBytes (3 * 1024 * 1024 + 17);
    auto edited = bytes;
    edited[bytes.getSize() - 1] ^= 1;
    auto editedEarlier = bytes;
    editedEarlier[1024 * 1024 + 5] ^= 1;

    const auto existing = writeOriginal (project.getSourcesFolder().getChildFile ("piece.wav"), edited);
    writeOriginal (project.getSourcesFolder().getChildFile ("other.wav"), editedEarlier);
    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), bytes);

    std::vector<double> progress;
    const auto result = bringSourceIntoProject (chosen, project, plentyOfDisk, [&] (double soFar) { progress.push_back (soFar); return true; });

    CHECK (result.file.getFileName() == "piece (2).wav");
    CHECK (result.isNewCopy);
    CHECK (readBytes (result.file) == bytes);
    CHECK (readBytes (existing) == edited);
    REQUIRE_FALSE (progress.empty());
    CHECK (std::is_sorted (progress.begin(), progress.end()));
    CHECK (progress.front() > 0.0);
    CHECK (progress.back() >= 1.0);
    CHECK (progress.back() <= 1.0);
}

TEST_CASE ("Cancelling while comparing leaves Sources as it was", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto bytes = someBytes (3 * 1024 * 1024);
    const auto existing = writeOriginal (project.getSourcesFolder().getChildFile ("piece.wav"), bytes);
    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), bytes);

    // No free disk space: only a comparison can be under way, as a copy would be refused.
    const auto result = bringSourceIntoProject (chosen, project, 0, [] (double) { return false; });

    CHECK (result.cancelled);
    CHECK (result.file == juce::File());
    CHECK (sourceFileNames (project) == juce::StringArray { "piece.wav" });
    CHECK (readBytes (existing) == bytes);
}

TEST_CASE ("A needed copy that does not fit in the free disk space is refused, leaving Sources as it was", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));

    const auto result = bringSourceIntoProject (chosen, project, 99);

    CHECK_THAT (result.refusal.toStdString(), ContainsSubstring ("Not enough free disk space"));
    CHECK (sourceFileNames (project).isEmpty());
}

TEST_CASE ("A file in Sources that can't be read counts as different, and an unreadable chosen file is refused", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto existing = writeOriginal (project.getSourcesFolder().getChildFile ("piece.wav"), someBytes (100));
    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));

    const auto makeUnreadable = [] (const juce::File& file) {
        std::filesystem::permissions (file.getFullPathName().toStdString(), std::filesystem::perms::none);

        if (juce::FileInputStream (file).openedOk())
            SKIP ("This system or user can read any file");
    };

    SECTION ("In Sources")
    {
        makeUnreadable (existing);
        const auto result = bringSourceIntoProject (chosen, project, plentyOfDisk);
        CHECK (result.file.getFileName() == "piece (2).wav");
        CHECK (result.isNewCopy);
    }

    SECTION ("Chosen")
    {
        makeUnreadable (chosen);
        const auto result = bringSourceIntoProject (chosen, project, plentyOfDisk);
        CHECK (result.refusal.isNotEmpty());
        CHECK (sourceFileNames (project) == juce::StringArray { "piece.wav" });
    }
}

TEST_CASE ("A symbolic link in Sources to the chosen file is not reused, so the Project gets its own copy", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));

    if (! chosen.createSymbolicLink (project.getSourcesFolder().getChildFile ("piece.wav"), false))
        SKIP ("This system or user can't create symbolic links");

    const auto result = bringSourceIntoProject (chosen, project, plentyOfDisk);
    CHECK (result.file.getFileName() == "piece (2).wav");
    CHECK (result.isNewCopy);
}

TEST_CASE ("Discarding a Source that could not be loaded deletes a new copy, but never a reused file", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto chosen = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));

    const auto copied = bringSourceIntoProject (chosen, project, plentyOfDisk);
    const auto reused = bringSourceIntoProject (chosen, project, plentyOfDisk);
    const auto chosenInside = bringSourceIntoProject (copied.file, project, plentyOfDisk);
    REQUIRE (copied.isNewCopy);

    discardUnusedSource (reused);
    discardUnusedSource (chosenInside);
    CHECK (copied.file.existsAsFile());

    discardUnusedSource (copied);
    CHECK_FALSE (copied.file.exists());
    CHECK (chosen.existsAsFile());
}

TEST_CASE ("A missing original file is refused with a message", "[project]")
{
    TestFolder test;
    const auto project = createIn (test.folder.getChildFile ("My Piece"));
    const auto result = bringSourceIntoProject (test.folder.getChildFile ("gone.wav"), project, plentyOfDisk);

    CHECK_FALSE (result.file.exists());
    CHECK (result.refusal.isNotEmpty());
}

TEST_CASE ("A Project opens from its folder or from its project file", "[project]")
{
    TestFolder test;
    const auto original = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));
    const auto saved = makeSavedProject (test.folder.getChildFile ("My Piece"), original);

    for (const auto& place : { saved.getFolder(), saved.file })
    {
        CAPTURE (place.getFullPathName());
        const auto result = readProject (place);
        REQUIRE (result.project.has_value());
        CHECK (*result.project == saved);
    }
}

TEST_CASE ("A folder without a project file, or a missing one, is refused with a message", "[project]")
{
    TestFolder test;

    for (const auto& place : { test.folder, test.folder.getChildFile ("nothing here") })
    {
        const auto result = readProject (place);
        CHECK_FALSE (result.project.has_value());
        CHECK (result.refusal.isNotEmpty());
    }
}

TEST_CASE ("A Project folder copied to another place opens there, on its own copies of its Sources", "[project]")
{
    TestFolder test;
    const auto original = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (100));
    const auto saved = makeSavedProject (test.folder.getChildFile ("here/My Piece"), original);

    const auto moved = test.folder.getChildFile ("there/My Piece");
    REQUIRE (moved.getParentDirectory().createDirectory());
    REQUIRE (saved.getFolder().moveFileTo (moved));

    const auto result = readProject (moved);
    REQUIRE (result.project.has_value());
    REQUIRE (result.project->sources.size() == 1);
    CHECK (result.project->getSourceFile (result.project->sources[0]) == moved.getChildFile ("Sources/piece.wav"));
    CHECK (result.project->getSourceFile (result.project->sources[0]).existsAsFile());
    CHECK (result.project->scores == saved.scores);
}

TEST_CASE ("A project file of a newer format version is refused, and left as it was", "[project]")
{
    TestFolder test;
    const auto file = test.folder.getChildFile ("My Piece.diffuscore");
    const juce::String text = R"(<DiffuScoreProject formatVersion="999"><Future/></DiffuScoreProject>)";
    REQUIRE (file.replaceWithText (text));

    const auto result = readProject (file);
    CHECK_FALSE (result.project.has_value());
    CHECK_THAT (result.refusal.toStdString(), ContainsSubstring ("newer version of DiffuScore"));
    CHECK (file.loadFileAsString() == text);
}

TEST_CASE ("Save Project As copies the whole folder, Sources included, under the new name, saving the Project's changes in the copy only", "[project]")
{
    TestFolder test;
    const auto bytes = someBytes (2000);
    const auto original = writeOriginal (test.folder.getChildFile ("piece.wav"), bytes);
    const auto saved = makeSavedProject (test.folder.getChildFile ("My Piece"), original);

    auto changed = saved;
    changed.scores[0].content.layout = changed.scores[0].content.layout.withAmplitudeScale (AmplitudeScale::decibel);

    const auto copyFolder = test.folder.getChildFile ("elsewhere/My Copy");
    REQUIRE (copyFolder.getParentDirectory().createDirectory());
    const auto result = saveProjectAs (changed, copyFolder);

    REQUIRE (result.project.has_value());
    CHECK (result.project->getName() == "My Copy");
    CHECK (result.project->file == copyFolder.getChildFile ("My Copy.diffuscore"));
    CHECK_FALSE (copyFolder.getChildFile ("My Piece.diffuscore").exists());
    CHECK (readBytes (copyFolder.getChildFile ("Sources/piece.wav")) == bytes);

    const auto copy = readProject (copyFolder);
    REQUIRE (copy.project.has_value());
    CHECK (copy.project->scores == changed.scores);
    CHECK (copy.project->sources == changed.sources);

    const auto originalProject = readProject (saved.getFolder());
    REQUIRE (originalProject.project.has_value());
    CHECK (*originalProject.project == saved);
}

TEST_CASE ("Save Project As is refused where something of the new name already is, or inside the Project itself", "[project]")
{
    TestFolder test;
    const auto original = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (10));
    const auto saved = makeSavedProject (test.folder.getChildFile ("My Piece"), original);

    const auto taken = test.folder.getChildFile ("Taken");
    REQUIRE (taken.createDirectory());

    for (const auto& place : { taken, saved.getFolder(), saved.getFolder().getChildFile ("Inside") })
    {
        CAPTURE (place.getFullPathName());
        const auto result = saveProjectAs (saved, place);
        CHECK_FALSE (result.project.has_value());
        CHECK (result.refusal.isNotEmpty());
    }

    CHECK_FALSE (saved.getFolder().getChildFile ("Inside").exists());
}

TEST_CASE ("A Source added to a Project brings a Score on it, named after it, with the Layout given", "[project]")
{
    Project empty;
    const auto layout = Layout::getDefault().withAmplitudeScale (AmplitudeScale::decibel);
    const auto project = withSourceAdded (empty, { "piece (2).wav", { 1, 10, 44100.0 } }, layout);

    REQUIRE (project.sources.size() == 1);
    CHECK (project.sources[0] == ProjectSource { "piece (2).wav", { 1, 10, 44100.0 } });
    REQUIRE (project.scores.size() == 1);
    CHECK (project.scores[0] == Score { "piece (2)", "piece (2).wav", { layout } });
}

TEST_CASE ("A replacement for a missing Source takes its place under every Score built on it, which keeps its Layout", "[project]")
{
    const auto layout = Layout::getDefault().withAmplitudeScale (AmplitudeScale::decibel);
    const auto project = withSourceAdded ({}, { "piece.wav", { 2, 10, 48000.0 } }, layout);
    const auto replaced = withSourceReplaced (project, "piece.wav", { "piece (2).flac", { 2, 12, 44100.0 } });

    REQUIRE (replaced.sources.size() == 1);
    CHECK (replaced.sources[0] == ProjectSource { "piece (2).flac", { 2, 12, 44100.0 } });
    REQUIRE (replaced.scores.size() == 1);
    CHECK (replaced.scores[0].sourceFileName == "piece (2).flac");
    CHECK (replaced.scores[0].content.layout == layout);
}

TEST_CASE ("A replacement Source that differs from the one recorded is described: its Channels, sample rate and length", "[project]")
{
    const SourceFormat recorded { 2, 480000, 48000.0 };

    CHECK_FALSE (describeSourceMismatch (recorded, recorded).has_value());
    CHECK_FALSE (describeSourceMismatch ({}, { 1, 10, 44100.0 }).has_value()); // nothing recorded to compare with

    const auto channels = describeSourceMismatch (recorded, { 1, 480000, 48000.0 });
    REQUIRE (channels.has_value());
    CHECK_THAT (channels->toStdString(), ContainsSubstring ("Mono"));
    CHECK_THAT (channels->toStdString(), ContainsSubstring ("Stereo"));

    const auto rate = describeSourceMismatch (recorded, { 2, 480000, 44100.0 });
    REQUIRE (rate.has_value());
    CHECK_THAT (rate->toStdString(), ContainsSubstring ("44100 Hz"));
    CHECK_THAT (rate->toStdString(), ContainsSubstring ("48000 Hz"));

    const auto length = describeSourceMismatch (recorded, { 2, 960000, 48000.0 });
    REQUIRE (length.has_value());
    CHECK_THAT (length->toStdString(), ContainsSubstring ("length"));
}

TEST_CASE ("Signs keep their times through a shorter replacement, saved and reopened, and the original's return", "[project]")
{
    TestFolder test;
    const auto original = writeOriginal (test.folder.getChildFile ("piece.wav"), someBytes (1000));
    const auto substitute = writeOriginal (test.folder.getChildFile ("substitute.wav"), someBytes (400));
    auto project = createIn (test.folder.getChildFile ("Piece"));
    const auto layout = Layout::getDefault().withAmplitudeScale (AmplitudeScale::decibel);
    const SourceFormat originalFormat { 2, 480000, 48000.0 }; // 10 s
    const auto originalCopy = bringSourceIntoProject (original, project, plentyOfDisk);
    REQUIRE (originalCopy.file.existsAsFile());
    project = withSourceAdded (project, { originalCopy.file.getFileName(), originalFormat }, layout);

    const std::vector<Sign> signs { { 0, { 8.0 }, 0.5, 0xffffffff, TextSign { "Hidden" } },
                                    { 1, { 2.0, 6.5 }, 0.25, 0xffff0000, ShapeSign { ShapeSign::Form::arrow } } };
    project.scores[0].content.signs = signs;

    const auto replaceSavedAndReopened = [&] (const juce::File& file, const SourceFormat& format) {
        const auto brought = bringSourceIntoProject (file, project, plentyOfDisk);
        REQUIRE (brought.file.existsAsFile());
        CHECK (readBytes (brought.file) == readBytes (file));
        project = withSourceReplaced (project, project.sources[0].fileName, { brought.file.getFileName(), format });
        REQUIRE (writeProject (project).wasOk());
        const auto reopened = readProject (project.getFolder());
        REQUIRE (reopened.project.has_value());
        project = *reopened.project;
        REQUIRE (project.sources.size() == 1);
        CHECK (project.sources[0].format == format);
        CHECK (readBytes (project.getSourceFile (project.sources[0])) == readBytes (file));
        REQUIRE (project.scores.size() == 1);
        CHECK (project.scores[0].sourceFileName == project.sources[0].fileName);
        CHECK (project.scores[0].content.signs == signs);
        CHECK (project.scores[0].content.layout == layout);
    };

    replaceSavedAndReopened (substitute, { 2, 220500, 44100.0 }); // 5 s
    replaceSavedAndReopened (original, originalFormat);

    // The original's copy is used again, rather than copied a second time.
    CHECK (project.sources[0].fileName == "piece.wav");
    CHECK (sourceFileNames (project) == juce::StringArray { "piece.wav", "substitute.wav" });
}

TEST_CASE ("Signs that extend beyond the end of their Source are described, by elapsed time", "[project]")
{
    const auto withSigns = [] (const std::vector<SignTiming>& timings, const SourceFormat& format) {
        auto project = withSourceAdded ({}, { "piece.wav", format }, Layout::getDefault());
        for (const auto& timing : timings)
            project.scores[0].content.signs.push_back ({ 0, timing, 0.5, 0xffffffff, TextSign { "Fade" } });
        return project;
    };
    const SourceFormat fiveSeconds { 2, 220500, 44100.0 };

    // Up to the very end, a Sign is within the Source.
    CHECK_FALSE (describeSignsBeyondSource (withSigns ({ { 5.0 }, { 1.0, 5.0 } }, fiveSeconds), "piece.wav").has_value());

    const auto one = describeSignsBeyondSource (withSigns ({ { 1.0 }, { 4.0, 5.5 } }, fiveSeconds), "piece.wav");
    REQUIRE (one.has_value());
    CHECK_THAT (one->toStdString(), ContainsSubstring ("1 Sign extends"));

    auto project = withSigns ({ { 1.0 }, { 4.0, 5.5 }, { 8.0 } }, fiveSeconds);
    const auto two = describeSignsBeyondSource (project, "piece.wav");
    REQUIRE (two.has_value());
    CHECK_THAT (two->toStdString(), ContainsSubstring ("2 Signs extend"));

    SECTION ("Over every Score built on the Source, and no other")
    {
        project.sources.push_back ({ "other.wav", fiveSeconds });
        project.scores.push_back (project.scores[0]);
        project.scores.push_back (project.scores[0]);
        project.scores[2].sourceFileName = "other.wav";

        const auto described = describeSignsBeyondSource (project, "piece.wav");
        REQUIRE (described.has_value());
        CHECK_THAT (described->toStdString(), ContainsSubstring ("4 Signs extend"));
    }
}

TEST_CASE ("Moving a Sign keeps it within the Source, but never changes the times of one that extends beyond it", "[project]")
{
    const SignTiming interval { 2.0, 6.5 };

    CHECK (interval.movedTo (3.0, 10.0) == SignTiming { 3.0, 7.5 });
    CHECK (interval.movedTo (-1.0, 10.0) == SignTiming { 0.0, 4.5 });
    CHECK (interval.movedTo (9.0, 10.0) == SignTiming { 5.5, 10.0 });
    CHECK (SignTiming { 2.0 }.movedTo (12.0, 10.0) == SignTiming { 10.0 });

    // Under a shorter replacement Source: clipped but short enough to fit, longer than the Source, or hidden.
    CHECK (interval.movedTo (2.01, 5.0) == interval);
    CHECK (interval.movedTo (1.0, 4.0) == interval);
    CHECK (SignTiming { 8.0 }.movedTo (4.0, 5.0) == SignTiming { 8.0 });
}

TEST_CASE ("A launch argument names the Project to open, relative to the working directory", "[project]")
{
    TestFolder test;
    const auto created = createIn (test.folder.getChildFile ("My \"Loud\" Piece's end"));
    const auto name = created.getName();

    for (const auto& argument : { name, "./" + name, name + "/", "elsewhere/../" + name, created.getFolder().getFullPathName(),
                                  name + "/" + created.file.getFileName(), created.file.getFullPathName() })
    {
        CAPTURE (argument);
        const auto named = projectFromLaunchArguments ({ argument }, test.folder);
        REQUIRE (named.has_value());
        CHECK (readProject (*named).project == created);
    }

    for (const auto& argument : { ".", "./" })
    {
        CAPTURE (argument);
        const auto named = projectFromLaunchArguments ({ argument }, created.getFolder());
        REQUIRE (named.has_value());
        CHECK (readProject (*named).project == created);
    }
}

TEST_CASE ("Launch arguments name no Project when there are none, or the first is empty", "[project]")
{
    TestFolder test;
    CHECK_FALSE (projectFromLaunchArguments ({}, test.folder).has_value());
    CHECK_FALSE (projectFromLaunchArguments ({ "" }, test.folder).has_value());
}

TEST_CASE ("A launch argument naming nothing is refused when read, by its name", "[project]")
{
    TestFolder test;
    const auto named = projectFromLaunchArguments ({ "no such Project" }, test.folder);
    REQUIRE (named.has_value());
    CHECK (readProject (*named).refusal == "\"no such Project\" does not exist.");
}
