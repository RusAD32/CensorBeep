cmake_minimum_required(VERSION 3.22)

project(CensorBeep VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(JUCE_PATH "$ENV{JUCE_PATH}" CACHE PATH "Path to the JUCE source tree")

if (NOT JUCE_PATH)
    set(censor_beep_workspace_juce
        "${CMAKE_CURRENT_SOURCE_DIR}/../../JUCE-8.0.12")

    if (EXISTS "${censor_beep_workspace_juce}/CMakeLists.txt")
        set(JUCE_PATH "${censor_beep_workspace_juce}")
    endif()
endif()

if (JUCE_PATH)
    if (NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
        message(FATAL_ERROR "JUCE_PATH does not point to a JUCE source tree: ${JUCE_PATH}")
    endif()

    add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    find_package(JUCE CONFIG QUIET)

    if (NOT TARGET juce::juce_core)
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.12
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()
endif()

juce_add_plugin(CensorBeep
    VERSION 1.0.0
    COMPANY_NAME "RusAD"
    COMPANY_WEBSITE "https://github.com/RusAD32"
    BUNDLE_ID "org.rusad.CensorBeep"
    PLUGIN_MANUFACTURER_CODE RsAD
    PLUGIN_CODE CnBp
    FORMATS VST3 Standalone
    PRODUCT_NAME "CensorBeep"
    DESCRIPTION "Click-free 1000 Hz censor tone"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    VST3_CATEGORIES Fx)

juce_generate_juce_header(CensorBeep)

juce_add_binary_data(CensorBeepResources
    NAMESPACE BinaryData
    SOURCES
        Resources/RusADLogo.svg)

configure_file(
    Resources/moduleinfo.json.in
    "${CMAKE_CURRENT_BINARY_DIR}/CensorBeep-moduleinfo.json"
    @ONLY)

target_sources(CensorBeep PRIVATE
    Source/ParameterIds.h
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp)

target_include_directories(CensorBeep PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(CensorBeep PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(CensorBeep
    PRIVATE
        CensorBeepResources
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_custom_command(TARGET CensorBeep_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:CensorBeep_VST3>/../Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/CensorBeep-moduleinfo.json"
        "$<TARGET_FILE_DIR:CensorBeep_VST3>/../Resources/moduleinfo.json"
    VERBATIM)

if (APPLE)
    add_custom_command(TARGET CensorBeep_VST3 POST_BUILD
        COMMAND /usr/bin/codesign --force --deep --sign -
            "$<TARGET_BUNDLE_DIR:CensorBeep_VST3>"
        VERBATIM)

    add_custom_command(TARGET CensorBeep_Standalone POST_BUILD
        COMMAND /usr/bin/codesign --force --deep --sign -
            "$<TARGET_BUNDLE_DIR:CensorBeep_Standalone>"
        VERBATIM)
endif()

option(CENSOR_BEEP_BUILD_TESTS "Build the CensorBeep tests" ON)
set(CENSOR_BEEP_PLUGINVAL_EXECUTABLE "" CACHE FILEPATH
    "Optional pluginval executable used by the CensorBeepPluginval target")
option(CENSOR_BEEP_PLUGINVAL_SKIP_GUI_TESTS
    "Skip pluginval tests that require an interactive desktop" OFF)

if (CENSOR_BEEP_PLUGINVAL_EXECUTABLE)
    if (NOT EXISTS "${CENSOR_BEEP_PLUGINVAL_EXECUTABLE}")
        message(FATAL_ERROR
            "CENSOR_BEEP_PLUGINVAL_EXECUTABLE does not exist: ${CENSOR_BEEP_PLUGINVAL_EXECUTABLE}")
    endif()

    set(censor_beep_pluginval_output
        "${CMAKE_CURRENT_BINARY_DIR}/pluginval-results")
    get_target_property(censor_beep_pluginval_target
        CensorBeep_VST3 JUCE_PLUGIN_ARTEFACT_FILE)

    if (NOT censor_beep_pluginval_target)
        message(FATAL_ERROR
            "JUCE_PLUGIN_ARTEFACT_FILE is not set for CensorBeep_VST3")
    endif()

    set(censor_beep_pluginval_arguments
        --strictness-level 5
        --validate-in-process)

    if (CENSOR_BEEP_PLUGINVAL_SKIP_GUI_TESTS)
        list(APPEND censor_beep_pluginval_arguments --skip-gui-tests)
    endif()

    add_custom_target(CensorBeepPluginval
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${censor_beep_pluginval_output}"
        COMMAND "${CENSOR_BEEP_PLUGINVAL_EXECUTABLE}"
            ${censor_beep_pluginval_arguments}
            --output-dir "${censor_beep_pluginval_output}"
            "${censor_beep_pluginval_target}"
        DEPENDS CensorBeep_VST3
        USES_TERMINAL
        VERBATIM)
endif()

if (CENSOR_BEEP_BUILD_TESTS)
    enable_testing()

    add_executable(CensorBeepTests)
    target_sources(CensorBeepTests PRIVATE Tests/ProcessorTests.cpp)
    target_include_directories(CensorBeepTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
        "${CMAKE_CURRENT_BINARY_DIR}/CensorBeep_artefacts/JuceLibraryCode"
        "${JUCE_MODULES_DIR}")
    target_compile_definitions(CensorBeepTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(CensorBeepTests PRIVATE
        CensorBeep
        CensorBeepResources
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_test(NAME CensorBeep.Processor COMMAND CensorBeepTests)
    set_tests_properties(CensorBeep.Processor PROPERTIES TIMEOUT 60)

    if (WIN32 OR UNIX)
        add_executable(CensorBeepVST3FactoryTests)
        target_sources(CensorBeepVST3FactoryTests PRIVATE
            Tests/VST3FactoryTests.cpp
            "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK/pluginterfaces/base/coreiids.cpp"
            "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK/public.sdk/source/vst/vstinitiids.cpp")
        target_include_directories(CensorBeepVST3FactoryTests SYSTEM PRIVATE
            "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK")
        target_compile_features(CensorBeepVST3FactoryTests PRIVATE cxx_std_20)
        target_link_libraries(CensorBeepVST3FactoryTests PRIVATE
            juce::juce_recommended_warning_flags)

        if (APPLE)
            target_link_libraries(CensorBeepVST3FactoryTests PRIVATE
                "-framework CoreFoundation")
        elseif (UNIX)
            target_link_libraries(CensorBeepVST3FactoryTests PRIVATE
                ${CMAKE_DL_LIBS})
        endif()

        add_dependencies(CensorBeepVST3FactoryTests CensorBeep_VST3)
        add_test(NAME CensorBeep.VST3Factory
            COMMAND CensorBeepVST3FactoryTests "$<TARGET_FILE:CensorBeep_VST3>")
        set_tests_properties(CensorBeep.VST3Factory PROPERTIES TIMEOUT 60)
    endif()
endif()
