# CensorBeep

[Русский](README_RU.md) · English

> **AI disclosure** — AI tools were used during the development of CensorBeep.

CensorBeep by RusAD replaces a word or phrase with a 1 kHz beep. Hold a button to try it during playback, then automate the same control to make the edit repeatable.

## Main features

- Works on mono and stereo tracks. Both stereo channels play the same tone.
- A short 2 ms fade at each end helps prevent clicks.
- Set the tone level independently of the recording, from −60 to 0 dB. The default is −12 dB.

## Download and install

<img src="docs/steinberg-compatible.png" width="90" alt="VST® Compatible">

Download the **VST® 3** archive for your system and the [license notices](docs/NOTICES.txt) from [Releases](https://github.com/RusAD32/CensorBeep/releases/latest).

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

The complete plug-in, including [JUCE 8.0.12](https://github.com/juce-framework/JUCE/blob/8.0.12/LICENSE.md), is distributed under **GNU AGPLv3**. Each [release](https://github.com/RusAD32/CensorBeep/releases) links to the corresponding source. See [license texts and third-party notices](docs/NOTICES.txt) before redistributing a build.

VST is a registered trademark of Steinberg Media Technologies GmbH.
