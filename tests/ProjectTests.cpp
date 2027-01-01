#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <LayoutXml.h>
#include <Project.h>

using namespace diffuscore;
using Catch::Matchers::ContainsSubstring;

namespace
{
const juce::File someProjectFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("My Piece").getChildFile ("My Piece.diffuscore");

/** A Layout using every part a project file must keep: an empty Lane, Layers placed, translucent and recoloured, and
    every scale changed from the factory default. */
Layout makeRichLayout()
{
    return Layout::make ({
                             { 1, {} },
                             { 3, { LayerKind::spectrogram, { LayerKind::waveform, 0.123456789012345, 0.5 } } },
                             { 2, { LayerKind::waveformLeft, { LayerKind::waveformRight, 0.5, 0.5 } } },
                         })
        ->withLayerOpacity (1, LayerKind::waveform, 1.0 / 3.0)
        .withLayerColour (1, LayerKind::waveform, 1, 0xff102030)
        .withLayerColour (2, LayerKind::waveformRight, 0, 0xff00ff00)
        .withAmplitudeScale (AmplitudeScale::decibel)
        .withDecibelFloor (DecibelFloor::minus72)
        .withFrequencyScale (FrequencyScale::linear);
}

Project makeProject (SourceFormat format, Layout layout)
{
    Project project;
    project.file = someProjectFile;
    project.sources.push_back ({ "piece.wav", format });
    project.scores.push_back ({ "piece", "piece.wav", { std::move (layout) } });
    return project;
}

ProjectResult readBack (const Project& project)
{
    const auto xml = projectToXml (project);
    REQUIRE (xml != nullptr);
    // Through text, as on disk.
    return projectFromXml (juce::parseXML (xml->toString()).get(), project.file);
}

/** The project read from this text, as if it were the file someProjectFile. */
ProjectResult readText (const juce::String& text)
{
    return projectFromXml (juce::parseXML (text).get(), someProjectFile);
}
} // namespace

TEST_CASE ("A Project survives being written and read back: its Source, and its Score's Lanes, Layers and scales", "[project]")
{
    const auto project = makeProject ({ 2, 1234567, 48000.0 }, makeRichLayout());
    const auto result = readBack (project);

    REQUIRE (result.project.has_value());
    CHECK (*result.project == project);
    CHECK (result.project->scores.at (0).content.layout == makeRichLayout());
}

TEST_CASE ("A Project on a mono Source survives being written and read back", "[project]")
{
    const auto layout = Layout::make ({ { 1, { LayerKind::waveformLeft } }, { 1, { LayerKind::spectrogram } } });
    REQUIRE (layout.has_value());
    const auto project = makeProject ({ 1, 441, 44100.0 }, *layout);
    const auto result = readBack (project);

    REQUIRE (result.project.has_value());
    CHECK (*result.project == project);
    CHECK (result.project->sources.at (0).format.numChannels == 1);
}

TEST_CASE ("A Project with a point Text Sign preserves its Lane, placement and style in format 2", "[project]")
{
    auto project = makeProject ({ 2, 1234567, 48000.0 }, makeRichLayout());
    project.scores.front().content.signs.push_back ({ 2, { 10.123456789012345 }, 0.625, 0xffc0ffee, TextSign { "L < R & fade", 27 } });

    CHECK (projectToXml (project)->getIntAttribute ("formatVersion") == 2);
    const auto result = readBack (project);
    REQUIRE (result.project.has_value());
    CHECK (*result.project == project);
}

TEST_CASE ("An empty Project, with no Source or Score yet, survives being written and read back", "[project]")
{
    Project project;
    project.file = someProjectFile;
    const auto result = readBack (project);

    REQUIRE (result.project.has_value());
    CHECK (result.project->sources.empty());
    CHECK (result.project->scores.empty());
}

TEST_CASE ("A Project's name is its folder's name", "[project]")
{
    CHECK (makeProject ({}, Layout::getDefault()).getName() == "My Piece");
}

TEST_CASE ("A project file refers to its Sources by paths relative to the Project folder", "[project]")
{
    const auto xml = projectToXml (makeProject ({ 2, 10, 48000.0 }, Layout::getDefault()));
    const auto text = xml->toString();

    CHECK_THAT (text.toStdString(), ContainsSubstring ("\"Sources/piece.wav\""));
    CHECK_FALSE (text.contains (someProjectFile.getParentDirectory().getFullPathName()));
}

TEST_CASE ("A project file with a newer format version is refused with a message", "[project]")
{
    const auto result = readText (R"(<DiffuScoreProject formatVersion="999"><Sources/><Scores/></DiffuScoreProject>)");

    CHECK_FALSE (result.project.has_value());
    CHECK_THAT (result.refusal.toStdString(), ContainsSubstring ("made with a newer version of DiffuScore"));
}

TEST_CASE ("A project file of an earlier format version, or none, opens", "[project]")
{
    for (const auto* root : { R"(<DiffuScoreProject formatVersion="0">)", R"(<DiffuScoreProject>)", R"(<DiffuScoreProject formatVersion="x">)" })
    {
        CAPTURE (root);
        const auto result = readText (juce::String (root) + R"(<Sources><Source path="Sources/a.wav"/></Sources></DiffuScoreProject>)");
        REQUIRE (result.project.has_value());
        CHECK (result.project->sources.size() == 1);
    }
}

TEST_CASE ("A file that is not a project file is refused with a message", "[project]")
{
    for (const auto* text : { "", "not XML", "<Layout/>", "<html><body/></html>" })
    {
        CAPTURE (text);
        const auto result = readText (text);
        CHECK_FALSE (result.project.has_value());
        CHECK (result.refusal.isNotEmpty());
    }
}

TEST_CASE ("A project file with missing optional elements opens with defaults", "[project]")
{
    const auto result = readText (R"(<DiffuScoreProject formatVersion="1">
                                       <Sources><Source path="Sources/piece.flac"/></Sources>
                                       <Scores><Score source="Sources/piece.flac"/></Scores>
                                     </DiffuScoreProject>)");

    REQUIRE (result.project.has_value());
    REQUIRE (result.project->sources.size() == 1);
    CHECK (result.project->sources[0].fileName == "piece.flac");
    CHECK (result.project->sources[0].format == SourceFormat {}); // not recorded: nothing to compare a replacement with
    REQUIRE (result.project->scores.size() == 1);
    CHECK (result.project->scores[0].name == "piece");
    CHECK (result.project->scores[0].sourceFileName == "piece.flac");
    CHECK (result.project->scores[0].content.layout == Layout::getDefault());
    CHECK (result.project->scores[0].content.signs.empty());
}

TEST_CASE ("A Layout in a project file uses the factory default for any part that is missing or not valid", "[project]")
{
    const auto readLayout = [] (const juce::String& layoutXml) {
        const auto result = readText (R"(<DiffuScoreProject formatVersion="1"><Sources><Source path="Sources/a.wav"/></Sources>
                                         <Scores><Score source="Sources/a.wav">)"
                                      + layoutXml + "</Score></Scores></DiffuScoreProject>");
        REQUIRE (result.project.has_value());
        REQUIRE (result.project->scores.size() == 1);
        return result.project->scores[0].content.layout;
    };

    SECTION ("Missing or unknown scales: the factory default's")
    {
        for (const auto* layout : { R"(<Layout><Lane><Layer kind="waveform"/></Lane></Layout>)",
                                    R"(<Layout amplitudeScale="log" decibelFloor="-61" frequencyScale="Mel"><Lane><Layer kind="waveform"/></Lane></Layout>)" })
        {
            CAPTURE (layout);
            const auto read = readLayout (layout);
            CHECK (read.getAmplitudeScale() == AmplitudeScale::linear);
            CHECK (read.getDecibelFloor() == DecibelFloor::minus60);
            CHECK (read.getFrequencyScale() == FrequencyScale::mel);
        }
    }

    SECTION ("A Layer with a missing or invalid place, opacity or colours: at full height, opaque, in its default colours")
    {
        for (const auto* layer : { R"(<Layer kind="waveform"/>)",
                                   R"(<Layer kind="waveform" top="0.5" height="0.6" opacity="1.5" colours="ff5ec8f0"/>)",
                                   R"(<Layer kind="waveform" top="-0.1" height="0.5" opacity="nan" colours="ff5ec8f0 80f0a35e"/>)",
                                   R"(<Layer kind="waveform" top="a" height="0" opacity="x" colours="FF5EC8F0 fff0a35e"/>)",
                                   R"(<Layer kind="waveform" top="0.5" colours="ff5ec8f0 fff0a35e 00000000"/>)" })
        {
            CAPTURE (layer);
            const auto read = readLayout (juce::String ("<Layout><Lane heightShare=\"1\">") + layer + "</Lane></Layout>");
            CHECK (read == Layout::make ({ { 1, { LayerKind::waveform } } }));
        }
    }

    SECTION ("A Lane with a missing or invalid height share: a share of 1")
    {
        for (const auto* share : { "", "0", "-2", "1.5", "x", "99999999999" })
        {
            CAPTURE (share);
            const auto read = readLayout (R"(<Layout><Lane heightShare="3"><Layer kind="spectrogram"/></Lane><Lane heightShare=")"
                                          + juce::String (share) + R"("/></Layout>)");
            CHECK (read == Layout::make ({ { 3, { LayerKind::spectrogram } }, { 1, {} } }));
        }
    }

    SECTION ("A Layer of an unknown kind, or of a kind already in its Lane, is left out")
    {
        const auto read = readLayout (R"(<Layout><Lane heightShare="1"><Layer kind="sonogram"/><Layer kind="spectrogram"/>
                                         <Layer kind="spectrogram" top="0" height="0.5"/></Lane></Layout>)");
        CHECK (read == Layout::make ({ { 1, { LayerKind::spectrogram } } }));
    }

    SECTION ("No Lanes, or no Layer in any: the factory default Lanes, keeping the scales")
    {
        for (const auto* layout : { R"(<Layout frequencyScale="linear"/>)", R"(<Layout frequencyScale="linear"><Lane/><Lane><Layer kind="x"/></Lane></Layout>)" })
        {
            CAPTURE (layout);
            CHECK (readLayout (layout) == Layout::getDefault().withFrequencyScale (FrequencyScale::linear));
        }
    }
}

TEST_CASE ("Elements a project file may hold in later versions, such as Signs, are ignored", "[project]")
{
    const auto result = readText (R"(<DiffuScoreProject formatVersion="1">
                                       <Sources><Source path="Sources/a.wav" channels="2" sampleRate="48000" lengthInFrames="10"><Note/></Source></Sources>
                                       <Scores><Score name="a" source="Sources/a.wav"><Signs><Sign/></Signs>
                                         <Layout><Lane heightShare="1"><Layer kind="spectrogram"/><Extra/></Lane></Layout></Score></Scores>
                                       <Playlists/>
                                     </DiffuScoreProject>)");

    auto expected = makeProject ({ 2, 10, 48000.0 }, *Layout::make ({ { 1, { LayerKind::spectrogram } } }));
    expected.sources[0].fileName = expected.scores[0].sourceFileName = "a.wav";
    expected.scores[0].name = "a";

    REQUIRE (result.project.has_value());
    CHECK (*result.project == expected);
}

TEST_CASE ("Source paths outside the Project's Sources folder are not followed", "[project]")
{
    for (const auto* path : { "../piece.wav", "Sources/../../piece.wav", "/home/piece.wav", "Sources/sub/piece.wav", "Sources/", "Sources/..", "piece.wav", "C:\\piece.wav", "Sources\\piece.wav" })
    {
        CAPTURE (path);
        const auto result = readText (R"(<DiffuScoreProject formatVersion="1"><Sources><Source path=")" + juce::String (path)
                                      + R"("/></Sources><Scores><Score source=")" + juce::String (path) + R"("/></Scores></DiffuScoreProject>)");
        REQUIRE (result.project.has_value());
        CHECK (result.project->sources.empty());
        CHECK (result.project->scores.empty());
    }
}
