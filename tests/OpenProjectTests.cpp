#include "TestFolder.h"

#include <catch2/catch_test_macros.hpp>

#include <OpenProject.h>
#include <ProjectFolder.h>

using namespace diffuscore;

namespace
{
const ProjectSource piece { "piece.wav", { 2, 1440000, 48000.0 } };
const ProjectSource substitute { "substitute.flac", { 2, 1323000, 44100.0 } };
const ProjectSource secondSubstitute { "substitute (2).flac", { 1, 441000, 44100.0 } };

const Sign point { 1, { 4.0 }, 0.5, 0xffffffff, TextSign { "Fade" } };
const Sign interval { 1, { 8.0, 12.0 }, 0.75, 0xffffffff, TextSign { "Rear" } };

Layout linearLayout() { return Layout::getDefault().withFrequencyScale (FrequencyScale::linear); }
Layout decibelLayout() { return Layout::getDefault().withAmplitudeScale (AmplitudeScale::decibel); }

OpenProject createIn (const TestFolder& test)
{
    auto created = OpenProject::create (test.folder.getChildFile ("Piece"));
    REQUIRE (created.project.has_value());
    return std::move (*created.project);
}

/** An open Project on piece, with this saved as its Score's content. */
OpenProject createSaved (const TestFolder& test, const ScoreContent& content)
{
    auto open = createIn (test);
    REQUIRE (open.addSource (piece, content.layout).wasOk());
    open.editScore (content);
    REQUIRE (open.save().wasOk());
    return open;
}

/** What the project file in this folder holds, read anew. */
Project readFrom (const juce::File& folder)
{
    auto read = readProject (folder);
    REQUIRE (read.project.has_value());
    return *read.project;
}

Project readFile (const OpenProject& open) { return readFrom (open.getProject().getFolder()); }

/** The current content of the open Score, which must be there. */
ScoreContent contentOf (const OpenProject& open)
{
    REQUIRE (open.getScore() != nullptr);
    return open.getScore()->content;
}

/** Checks that this Project lists this Source alone, with its one Score on it holding this content. */
void checkHolds (const Project& project, const ProjectSource& source, const ScoreContent& content)
{
    CHECK (project.sources == std::vector { source });
    REQUIRE (project.scores.size() == 1);
    CHECK (project.scores[0].sourceFileName == source.fileName);
    CHECK (project.scores[0].content == content);
}

/** While it lives, every write of this project file fails, even for root: a folder that is not empty is in its
    place. The file then returns as it was. */
struct BlockedProjectFile
{
    explicit BlockedProjectFile (const OpenProject& open)
        : file (open.getProject().file), aside (file.getSiblingFile ("aside"))
    {
        REQUIRE (file.moveFileTo (aside));
        REQUIRE (file.getChildFile ("something").create().wasOk());
    }

    ~BlockedProjectFile()
    {
        file.deleteRecursively();
        aside.moveFileTo (file);
    }

    const juce::File file, aside;
};
} // namespace

TEST_CASE ("A Project just created or opened has no unsaved changes and no history", "[open-project]")
{
    TestFolder test;
    const auto checkFresh = [] (const OpenProject& open) {
        CHECK_FALSE (open.hasUnsavedChanges());
        CHECK_FALSE (open.canUndo());
        CHECK_FALSE (open.canRedo());
    };

    auto open = createIn (test);
    checkFresh (open);
    CHECK (open.getScore() == nullptr);
    CHECK_FALSE (open.editScore ({ linearLayout() })); // no Score to edit yet
    checkFresh (open);

    REQUIRE (open.addSource (piece, Layout::getDefault()).wasOk());
    REQUIRE (open.editScore ({ linearLayout(), { point } }));
    REQUIRE (open.save().wasOk());

    auto reopened = OpenProject::open (open.getProject().getFolder());
    REQUIRE (reopened.project.has_value());
    checkFresh (*reopened.project);
    CHECK (reopened.project->getProject() == open.getProject());
}

TEST_CASE ("A Project that can't be opened or created is refused with a message", "[open-project]")
{
    TestFolder test;

    for (const auto& result : { OpenProject::open (test.folder), OpenProject::create (test.folder) })
    {
        CHECK_FALSE (result.project.has_value());
        CHECK (result.refusal.isNotEmpty());
    }
}

TEST_CASE ("Undo and redo step through interleaved Sign and Layout edits", "[open-project]")
{
    TestFolder test;
    const auto initial = Layout::getDefault();
    auto open = createSaved (test, { initial });
    const auto reduced = linearLayout().withLaneRemoved (1);
    REQUIRE (reduced.getLanes().size() == 1);

    CHECK (open.editScore ({ initial, { point } }));
    CHECK (open.editScore ({ linearLayout(), { point } }));
    CHECK (open.editScore ({ linearLayout(), { point, interval } }));
    CHECK (open.editScore (contentOf (open).withLaneRemoved (1)));

    const std::vector<ScoreContent> states {
        { initial }, { initial, { point } }, { linearLayout(), { point } }, { linearLayout(), { point, interval } }, { reduced }
    };
    CHECK (contentOf (open) == states[4]);

    for (size_t i = 4; i-- > 0;)
    {
        REQUIRE (open.undo());
        CHECK (contentOf (open) == states[i]);
    }

    CHECK_FALSE (open.canUndo());
    CHECK_FALSE (open.undo());
    CHECK_FALSE (open.editScore (states[0])); // no change: what was undone can still be redone

    for (size_t i = 1; i < states.size(); ++i)
    {
        REQUIRE (open.redo());
        CHECK (contentOf (open) == states[i]);
    }

    CHECK_FALSE (open.canRedo());
    CHECK_FALSE (open.redo());

    REQUIRE (open.undo());
    CHECK (open.editScore ({ linearLayout(), { interval, point } }));
    CHECK_FALSE (open.canRedo());
}

TEST_CASE ("Unsaved changes are what the project file does not hold, through edits, undo, redo and Save", "[open-project]")
{
    TestFolder test;
    auto open = createSaved (test, { Layout::getDefault() });
    REQUIRE_FALSE (open.hasUnsavedChanges());
    const auto before = readFile (open);

    REQUIRE (open.editScore ({ linearLayout(), { point } }));
    CHECK (open.hasUnsavedChanges());
    CHECK (readFile (open) == before);

    REQUIRE (open.undo());
    CHECK_FALSE (open.hasUnsavedChanges());
    REQUIRE (open.redo());
    CHECK (open.hasUnsavedChanges());

    REQUIRE (open.save().wasOk());
    CHECK_FALSE (open.hasUnsavedChanges());
    checkHolds (readFile (open), piece, { linearLayout(), { point } });

    // The history outlives Save, and the saved state is now after the edit.
    REQUIRE (open.undo());
    CHECK (open.hasUnsavedChanges());
    REQUIRE (open.redo());
    CHECK_FALSE (open.hasUnsavedChanges());
}

TEST_CASE ("A Save that fails leaves the project file as it was and the changes unsaved", "[open-project]")
{
    TestFolder test;
    auto open = createSaved (test, { Layout::getDefault() });
    REQUIRE (open.editScore ({ linearLayout(), { point } }));

    {
        const BlockedProjectFile blocked (open);
        CHECK (open.save().failed());
    }

    CHECK (open.hasUnsavedChanges());
    CHECK (open.canUndo());
    checkHolds (readFile (open), piece, { Layout::getDefault() });

    CHECK (open.save().wasOk());
    CHECK_FALSE (open.hasUnsavedChanges());
    checkHolds (readFile (open), piece, { linearLayout(), { point } });
}

TEST_CASE ("A Project carries on in the copy made by Save Project As, saved, with its history", "[open-project]")
{
    TestFolder test;
    auto open = createSaved (test, { Layout::getDefault() });
    const auto original = open.getProject();
    REQUIRE (open.editScore ({ linearLayout(), { point } }));

    const auto copyFolder = test.folder.getChildFile ("Copy");
    const auto copied = saveProjectAs (open.getProject(), copyFolder);
    REQUIRE (copied.project.has_value());
    open.continueInCopy (*copied.project);

    CHECK (open.getProject().getFolder() == copyFolder);
    CHECK_FALSE (open.hasUnsavedChanges());
    checkHolds (readFrom (copyFolder), piece, { linearLayout(), { point } });

    REQUIRE (open.undo());
    CHECK (open.hasUnsavedChanges());

    // From here on, only the copy is written: by a Source change as by Save.
    REQUIRE (open.replaceSource (piece.fileName, substitute).wasOk());
    checkHolds (readFrom (copyFolder), substitute, { linearLayout(), { point } });
    REQUIRE (open.save().wasOk());
    checkHolds (readFrom (copyFolder), substitute, { Layout::getDefault() });
    CHECK (readFrom (original.getFolder()) == original);
}

TEST_CASE ("A Source added is in the project file at once, and edits made to its Score since are not", "[open-project]")
{
    TestFolder test;
    auto open = createIn (test);

    REQUIRE (open.addSource (piece, decibelLayout()).wasOk());
    CHECK_FALSE (open.hasUnsavedChanges());
    CHECK_FALSE (open.canUndo());
    checkHolds (readFile (open), piece, { decibelLayout() });

    REQUIRE (open.editScore ({ linearLayout(), { point } }));
    CHECK (open.hasUnsavedChanges());
    checkHolds (readFile (open), piece, { decibelLayout() });
}

TEST_CASE ("A Source replaced is in the project file at once, and the Score's unsaved edits stay unsaved", "[open-project]")
{
    TestFolder test;
    const ScoreContent saved { decibelLayout(), { interval } };
    const ScoreContent edited { linearLayout(), { interval, point } };
    auto open = createSaved (test, saved);
    REQUIRE (open.editScore (edited));

    REQUIRE (open.replaceSource (piece.fileName, substitute).wasOk());
    CHECK (open.hasUnsavedChanges());
    checkHolds (open.getProject(), substitute, edited);
    checkHolds (readFile (open), substitute, saved);

    // The history is kept, and undoing the edit leaves what was written.
    REQUIRE (open.undo());
    checkHolds (open.getProject(), substitute, saved);
    CHECK_FALSE (open.hasUnsavedChanges());
}

TEST_CASE ("After a Source replacement that could not be written, the next one writes the current Source", "[open-project]")
{
    TestFolder test;
    const ScoreContent saved { decibelLayout(), { interval } };
    const ScoreContent edited { linearLayout(), { point } };
    auto open = createSaved (test, saved);
    REQUIRE (open.editScore (edited));

    {
        const BlockedProjectFile blocked (open);
        CHECK (open.replaceSource (piece.fileName, substitute).failed());
    }

    checkHolds (open.getProject(), substitute, edited);
    checkHolds (readFile (open), piece, saved);
    REQUIRE (open.undo());
    CHECK (open.hasUnsavedChanges()); // the Source is not in the file
    REQUIRE (open.redo());

    REQUIRE (open.replaceSource (substitute.fileName, secondSubstitute).wasOk());
    checkHolds (open.getProject(), secondSubstitute, edited);
    checkHolds (readFile (open), secondSubstitute, saved);
    CHECK (open.hasUnsavedChanges());
    REQUIRE (open.undo());
    CHECK_FALSE (open.hasUnsavedChanges());
}

TEST_CASE ("After a first Source that could not be written, replacing it writes the Layout its Score started with", "[open-project]")
{
    TestFolder test;
    auto open = createIn (test);

    {
        const BlockedProjectFile blocked (open);
        CHECK (open.addSource (piece, decibelLayout()).failed());
    }

    CHECK (open.hasUnsavedChanges());
    checkHolds (open.getProject(), piece, { decibelLayout() });
    CHECK (readFile (open).sources.empty());
    REQUIRE (open.editScore ({ linearLayout(), { point } }));

    REQUIRE (open.replaceSource (piece.fileName, substitute).wasOk());
    checkHolds (readFile (open), substitute, { decibelLayout() });
    checkHolds (open.getProject(), substitute, { linearLayout(), { point } });
    CHECK (open.hasUnsavedChanges());
}

TEST_CASE ("Saving after a Source change that could not be written puts the current Source in the project file", "[open-project]")
{
    TestFolder test;
    auto open = createSaved (test, { decibelLayout() });

    {
        const BlockedProjectFile blocked (open);
        CHECK (open.replaceSource (piece.fileName, substitute).failed());
    }

    REQUIRE (open.save().wasOk());
    CHECK_FALSE (open.hasUnsavedChanges());
    checkHolds (readFile (open), substitute, { decibelLayout() });
}
