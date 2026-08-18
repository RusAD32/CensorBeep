# CensorBeep

CensorBeep is a VST3 audio effect that replaces its mono or stereo input with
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
