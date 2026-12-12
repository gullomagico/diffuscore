#include "SourceLoading.h"

namespace diffuscore
{
namespace
{
constexpr int maxChannels = 2;

juce::String describeBytes (juce::uint64 bytes)
{
    return juce::File::descriptionOfSizeInBytes ((juce::int64) std::min<juce::uint64> (bytes, (juce::uint64) std::numeric_limits<juce::int64>::max()));
}

juce::String notEnoughMemory (const SourceFormat& format)
{
    return "Not enough memory to load this file: it needs " + describeBytes (estimatedDecodedBytes (format)) + " once decoded";
}

/** An AudioFormatManager with JUCE's basic formats (WAV, AIFF, FLAC, Ogg Vorbis, ...). */
struct BasicFormats : juce::AudioFormatManager
{
    BasicFormats() { registerBasicFormats(); }
};
} // namespace

SourceLoadResult SourceLoadResult::loaded (std::unique_ptr<Source> source)
{
    return { std::move (source), {}, false };
}

SourceLoadResult SourceLoadResult::refused (juce::String reason)
{
    return { nullptr, std::move (reason), false };
}

SourceLoadResult SourceLoadResult::cancelledLoad()
{
    return { nullptr, {}, true };
}

juce::String supportedFileWildcard()
{
    return BasicFormats().getWildcardForAllFormats();
}

juce::String describeSupportedFormats()
{
    auto names = juce::StringArray::fromTokens (supportedFileWildcard(), ";", {});

    for (auto& name : names)
        name = name.removeCharacters ("*.").trim().toUpperCase();

    names.removeEmptyStrings();
    names.removeDuplicates (true);
    return names.joinIntoString (", ");
}

juce::uint64 estimatedDecodedBytes (const SourceFormat& format)
{
    return (juce::uint64) std::max<juce::int64> (format.lengthInFrames, 0)
         * (juce::uint64) std::max (format.numChannels, 0)
         * sizeof (float);
}

std::optional<juce::String> refusalBeforeDecoding (const SourceFormat& format, juce::uint64 availableRamBytes)
{
    if (format.numChannels < 1 || format.lengthInFrames < 1)
        return juce::String ("This file contains no audio.");

    if (format.numChannels > maxChannels)
        return "DiffuScore supports mono and stereo files. This file has "
               + juce::String (format.numChannels) + " Channels.";

    if (format.lengthInFrames > std::numeric_limits<int>::max())
        return juce::String ("This file is too long: DiffuScore can load at most ")
               + juce::String (std::numeric_limits<int>::max()) + " frames per Channel.";

    if (estimatedDecodedBytes (format) > availableRamBytes)
        return notEnoughMemory (format) + ", but only " + describeBytes (availableRamBytes) + " of RAM is available.";

    return std::nullopt;
}

std::optional<juce::String> refusalBeforeCopying (juce::int64 fileBytes, juce::int64 freeBytes)
{
    if (fileBytes <= freeBytes)
        return std::nullopt;

    return "Not enough free disk space to copy this file into the Project: it takes "
           + juce::File::descriptionOfSizeInBytes (fileBytes) + ", but only "
           + juce::File::descriptionOfSizeInBytes (std::max<juce::int64> (freeBytes, 0)) + " is free.";
}

SourceLoadResult decodeSource (juce::AudioFormatReader& reader,
                               const juce::String& fileName,
                               juce::uint64 availableRamBytes,
                               const DecodeProgressCallback& onProgress)
{
    const SourceFormat format { (int) reader.numChannels, reader.lengthInSamples, reader.sampleRate };

    DBG ("Loading \"" << fileName << "\" with the " << reader.getFormatName() << " reader: "
         << format.numChannels << " Channels, " << format.sampleRate << " Hz, "
         << format.lengthInFrames << " frames per Channel reported by the reader, "
         << describeBytes (estimatedDecodedBytes (format)) << " once decoded, "
         << describeBytes (availableRamBytes) << " of RAM available");

    if (auto refusal = refusalBeforeDecoding (format, availableRamBytes))
    {
        DBG ("Refused \"" << fileName << "\" before decoding: " << *refusal);
        return SourceLoadResult::refused (*refusal);
    }

    auto source = std::make_unique<Source>();
    source->fileName = fileName;
    source->sampleRate = format.sampleRate;

    try
    {
        source->samples.setSize (format.numChannels, (int) format.lengthInFrames);
    }
    catch (const std::bad_alloc&)
    {
        DBG ("Refused \"" << fileName << "\": allocating " << describeBytes (estimatedDecodedBytes (format)) << " for the samples threw std::bad_alloc");
        return SourceLoadResult::refused (notEnoughMemory (format) + ".");
    }

    constexpr int framesPerChunk = 1 << 16;
    const auto totalFrames = (int) format.lengthInFrames;

    for (int frame = 0; frame < totalFrames; frame += framesPerChunk)
    {
        const auto frames = std::min (framesPerChunk, totalFrames - frame);

        if (! reader.read (&source->samples, frame, frames, frame, true, true))
        {
            DBG ("Refused \"" << fileName << "\": the " << reader.getFormatName() << " reader failed to read frames "
                 << frame << " to " << (frame + frames - 1) << " of the " << totalFrames << " it reported."
                 << (reader.getFormatName() == "MP3 file"
                         ? " JUCE estimates the length of an MP3 file without a Xing/Info header from the size of its first frame,"
                           " so the reported length can exceed the frames the file contains."
                         : ""));
            return SourceLoadResult::refused ("The audio in this file could not be decoded.");
        }

        if (onProgress && ! onProgress ((double) (frame + frames) / totalFrames))
            return SourceLoadResult::cancelledLoad();
    }

    return SourceLoadResult::loaded (std::move (source));
}

SourceLoadResult loadSourceFile (const juce::File& file, juce::uint64 availableRamBytes, const DecodeProgressCallback& onProgress)
{
    if (file.isDirectory())
    {
        DBG ("Refused \"" << file.getFullPathName() << "\": it is a folder");
        return SourceLoadResult::refused ("\"" + file.getFileName() + "\" is a folder, not an audio file.");
    }

    auto stream = std::make_unique<juce::FileInputStream> (file);

    if (! file.existsAsFile() || ! stream->openedOk())
    {
        const auto reason = stream->getStatus().getErrorMessage();
        DBG ("Refused \"" << file.getFullPathName() << "\": the file could not be opened"
             << (file.existsAsFile() ? "" : " (it does not exist)") << ": " << reason);
        return SourceLoadResult::refused ("The file could not be opened"
                                          + (reason.isNotEmpty() ? ": " + reason : juce::String (".")));
    }

    BasicFormats formats;
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::move (stream)));

    if (reader == nullptr)
    {
        DBG ("Refused \"" << file.getFullPathName() << "\": no registered format ("
             << formats.getWildcardForAllFormats() << ") could create a reader for it");
        return SourceLoadResult::refused ("This is not a supported audio file. DiffuScore opens "
                                          + formats.getWildcardForAllFormats().removeCharacters ("*").replace (";", ", ") + " files.");
    }

    return decodeSource (*reader, file.getFileName(), availableRamBytes, onProgress);
}
} // namespace diffuscore
