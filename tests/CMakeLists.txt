add_executable(diffuscore_tests
    AmplitudeScaleTests.cpp
    AvailableMemoryTests.cpp
    FollowTests.cpp
    LanesTests.cpp
    LayoutTests.cpp
    OpenProjectTests.cpp
    OverviewTests.cpp
    PreferencesTests.cpp
    ProjectFolderTests.cpp
    ProjectTests.cpp
    RecentProjectsTests.cpp
    ScoreContentTests.cpp
    SourceLoadingTests.cpp
    SpectrogramTests.cpp
    TimeRulerTests.cpp
    TransportTests.cpp
    VisibleRangeTests.cpp
    VersionTests.cpp
    WaveformTests.cpp)

target_link_libraries(diffuscore_tests PRIVATE
    diffuscore_core
    Catch2::Catch2WithMain)

include(Catch)
catch_discover_tests(diffuscore_tests)

