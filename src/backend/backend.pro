TEMPLATE = lib

QT += qml quick sql multimedia
CONFIG += c++11 staticlib warn_on exceptions_off
android: QT += androidextras

!isEmpty(USE_SDL_GAMEPAD)|!isEmpty(USE_SDL_POWER): include($${TOP_SRCDIR}/thirdparty/link_to_sdl.pri)

isEmpty(USE_SDL_GAMEPAD): QT += gamepad

!isEmpty(INSIDE_FLATPAK): DEFINES *= PEGASUS_INSIDE_FLATPAK
msvc: DEFINES *= _USE_MATH_DEFINES


SOURCES += \
    Backend.cpp \
    FrontendLayer.cpp \
    PegasusAssets.cpp \
    ProcessLauncher.cpp \
    ScriptRunner.cpp \
    Paths.cpp \
    AppSettings.cpp \
    Log.cpp \
    Miximage.cpp \
    ThemeStore.cpp \
    Updater.cpp \
    BackupReset.cpp \
    MetadataAliases.cpp \
    Recovery.cpp \
    SetupState.cpp \
    SafeFile.cpp \
    CustomRules.cpp \
    Scraper.cpp \
    EsrbDescriptors.cpp \
    FolderCopy.cpp \
    SolidArt.cpp \
    LaunchBoxDb.cpp \
    RetroAchievements.cpp \
    AudioSpectrum.cpp \
    audio/LiveAudio.cpp \

HEADERS += \
    Backend.h \
    CliArgs.h \
    FrontendLayer.h \
    PegasusAssets.h \
    ProcessLauncher.h \
    ScriptRunner.h \
    Paths.h \
    AppSettings.h \
    Log.h \
    Miximage.h \
    ThemeStore.h \
    Updater.h \
    BackupReset.h \
    MetadataAliases.h \
    Recovery.h \
    SetupState.h \
    SafeFile.h \
    CustomRules.h \
    Scraper.h \
    EsrbDescriptors.h \
    FolderCopy.h \
    SolidArt.h \
    LaunchBoxDb.h \
    RetroAchievements.h \
    AudioSpectrum.h \
    audio/LiveAudio.h \
    audio/SpectrumMath.h \
    ScraperKeys.h \

include(imggen/imggen.pri)
include(model/model.pri)
include(parsers/parsers.pri)
include(platform/platform.pri)
include(providers/providers.pri)
include(types/types.pri)
include(utils/utils.pri)

DEFINES *= $${COMMON_DEFINES}

include($${TOP_SRCDIR}/thirdparty/thirdparty.pri)

# Pegasus X: the live audio spectrum reads Windows' output back (WASAPI)
