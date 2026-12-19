# CensorBeep developer guide

<img src="steinberg-compatible.png" width="90" alt="VST® Compatible">

[Back to CensorBeep](../README.md)

## Signal path and automation

CensorBeep is a VST® 3 audio effect that replaces its mono or stereo input with
a phase-reset 1000 Hz sine tone. The `Censor` and `Level` parameters are both
automatable.

- `Censor OFF`: sample-transparent pass-through after the transition.
- `Censor ON`: the input is fully replaced with the same phase-coherent sine
  in every output channel.
- Both directions use a fixed 2 ms constant-sum cosine crossfade.
- A new beep starts at phase zero. A fade reversed by rapid automation keeps
  its current phase and gain so the reversal remains continuous.
- `Level` ranges from -60 to 0 dB, defaults to -12 dB, and is smoothed over
  5 ms.

The censor transition is controlled by the `Censor` parameter, not by the
host's plug-in bypass control. The standard JUCE VST3 wrapper exposes the
parameter to automation and applies a received change at an audio-block
boundary.

## Build and test on macOS

The project uses CMake 3.22 or newer, C++20, and JUCE 8.0.12. It first looks
for the workspace checkout at `../../JUCE-8.0.12`, then for an installed JUCE
package, and finally falls back to FetchContent.

```sh
cmake --preset macos-debug-arm64
cmake --build --preset macos-debug-arm64 \
  --target CensorBeep_VST3 CensorBeep_Standalone \
           CensorBeepTests CensorBeepVST3FactoryTests
ctest --preset macos-debug-arm64
```

The Debug VST3 bundle is written to:

```text
build-macos/debug-arm64/CensorBeep_artefacts/Debug/VST3/CensorBeep.vst3
```

Universal macOS Release uses the `macos-release-universal` configure, build,
and test presets. Local bundles are ad-hoc signed; distribution still requires
a Developer ID signature and notarization.

## GitHub release builds

The **Release VST3 binaries** workflow runs on creation of a tag (any name)
and on publication of a GitHub release, including a prerelease. Branch pushes,
pull requests, tag updates and deletions do not build binaries. Tag creation
and release publication are separate events, so doing both can produce two runs.
The workflow uses GitHub-hosted runners and keeps the packaged plug-ins and
validation logs under **Actions → Release VST3 binaries → Artifacts** for 30 days.
It does not create releases or change release assets.

Each successful run produces a Windows x64 ZIP, a Linux x64 tar.gz and a
universal macOS ZIP (Apple Silicon and Intel). Extract the complete VST3 bundle.
The macOS build uses an ad-hoc signature.

## VST3 validation

CI gates the macOS, Windows and Linux release bundles on four CTest checks.
The processor and factory tests cover plug-in-specific behaviour. The Steinberg
VST3 SDK validator runs its extended suite (`-e`), and pluginval 1.0.4 runs at
strictness 10 with GUI tests and a reproducible random seed. Both tools load the
built VST3 bundle. The workflow retains the CTest log and pluginval report for
30 days, including on failure.

For the same checks locally, install [pluginval](https://github.com/Tracktion/pluginval/releases/tag/v1.0.4),
then use a native build with CMake 3.25 or newer and Git. On Linux, install
Xvfb and xauth for headless editor testing.

```sh
cmake --preset linux-release-x64 \
  -DCENSOR_BEEP_BUILD_VALIDATOR=ON \
  -DCENSOR_BEEP_PLUGINVAL_EXECUTABLE=/absolute/path/to/pluginval
cmake --build --preset linux-release-x64 --parallel 4 \
  --target CensorBeep_VST3 CensorBeepTests CensorBeepVST3FactoryTests
xvfb-run -a ctest --preset linux-release-x64 --no-tests=error --output-on-failure
```

The first build fetches Steinberg SDK 3.8.1 build 84 and builds just the validator
and its dependencies. To use an existing validator, configure with
`-DCENSOR_BEEP_BUILD_VALIDATOR=OFF -DCENSOR_BEEP_VST3_VALIDATOR=/absolute/path/to/validator`.
Both external checks are optional in a normal local build. With both configured,
run just those checks with `ctest --preset linux-release-x64 -L external` under
a display, or build the individual `CensorBeepSteinberg` and `CensorBeepPluginval` targets.

## Distribution

Include [NOTICES.txt](NOTICES.txt) with the plug-in. Link the matching tag archive and the [JUCE source](https://github.com/juce-framework/JUCE/archive/29396c22c93392d6738e021b83196283d6e4d850.tar.gz) alongside the downloads. Review the notices when upgrading JUCE. The compatibility logo belongs to Steinberg and follows its [usage guidelines](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST%2B3%2BLicensing/Usage%2Bguidelines.html).

VST is a registered trademark of Steinberg Media Technologies GmbH.
