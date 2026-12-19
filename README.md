# CensorBeep

[Русский](README_RU.md) · English

> **AI disclosure** — AI tools were used during the development of CensorBeep.

CensorBeep by RusAD replaces a word or phrase with a 1 kHz beep. Hold a button to try it during playback, then automate the same control to make the edit repeatable.

## Main features

- Works on mono and stereo tracks. Both stereo channels play the same tone.
- A short 2 ms fade at each end helps prevent clicks.
- Set the tone level independently of the recording, from −60 to 0 dB. The default is −12 dB.

## Download and install

Check [Releases](https://github.com/RusAD32/CensorBeep/releases) for a plug-in archive. If only source code is listed, sign in to GitHub and open a recent successful [VST3 build](https://github.com/RusAD32/CensorBeep/actions/workflows/ci.yml). Under **Artifacts**, choose `CensorBeep-VST3-…` for your system. Build downloads expire after 30 days.

Unpack the download, including any archive inside it. Copy the entire **CensorBeep.vst3** bundle into your VST3 folder.

| System | VST3 folder |
| --- | --- |
| Windows x64 | `C:\Program Files\Common Files\VST3` |
| macOS 11+ (Apple Silicon, Intel) | `~/Library/Audio/Plug-Ins/VST3` |
| Linux x64 | `~/.vst3` |

Restart your DAW or rescan its plug-ins.

## Quick start

1. Insert **CensorBeep** on the dialogue track. Everything on that track will be replaced during the beep. Keep music and effects on separate tracks if they should continue playing.
2. Start playback and hold **CENSOR**. Release it to hear the recording again.
3. Adjust **BEEP LEVEL** until the tone fits the surrounding dialogue. You can also type a value below the knob.

## Cover a word in the final mix

Show the **Censor** automation lane in your DAW. Draw a step up to **On** just before the word and a step down to **Off** just after it. Leave the plug-in enabled throughout. The **Level** automation lane controls the volume of the beep.

Check both ends of the edit in the rendered file. Your DAW can apply a change at an audio block boundary, and a little of the original sound passes through during the fades. If you can hear a consonant, extend the beep on that side. If you still hear the whole word, check for a parallel send or another copy of the voice.

## Help and technical details

Report problems through [GitHub Issues](https://github.com/RusAD32/CensorBeep/issues). Include your OS, DAW, plug-in version and audio buffer size.

See the [developer guide](docs/developer-guide.md) for automation timing, build instructions and tests.

## License

The original CensorBeep source code, including version 1.0.0, is available under the [MIT License](LICENSE). You can use, modify and distribute it commercially. Keep the copyright and license notice with copies or substantial portions of the code.

Third-party components retain their own licenses. If you distribute a build that includes JUCE, follow the applicable [JUCE 8 license terms](https://github.com/juce-framework/JUCE/blob/8.0.12/LICENSE.md).
