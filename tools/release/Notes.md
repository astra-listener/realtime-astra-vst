## Astra Listener for Windows x64

Play piano and see short musical observations in Cubase or on a phone or tablet on your music stand. This experimental build includes Musical Presence, session memory and the local companion display.

### Choose one download

- **[Windows installer](https://github.com/astra-listener/realtime-astra-vst/releases/download/v0.7.0/Astra-Listener-0.7.0-Windows-x64-Setup.exe)** — Close your audio hosts, then run Setup as administrator. It installs the VST3 for all users and offers Start menu shortcuts if Cubase 12 is in its standard location.
- **[Manual ZIP](https://github.com/astra-listener/realtime-astra-vst/releases/download/v0.7.0/Astra-Listener-0.7.0-Windows-x64.zip)** — Extract and copy the entire `Astra Listener.vst3` folder to `C:\Program Files\Common Files\VST3`. The launcher is optional.

The binaries are unsigned. Windows may show an unknown publisher warning. Download only from this repository and verify against [SHA256SUMS.txt](https://github.com/astra-listener/realtime-astra-vst/releases/download/v0.7.0/SHA256SUMS.txt). Cubase and API access are separate.

### First session

Insert Astra Listener on a piano channel. Choose **Mock**, press **Start** and play for 12 seconds for a free simulated response. To try the companion, open **Companion → Start sharing** on a trusted private network and scan the QR code. Keep the plug-in editor open. Local sharing uses unencrypted HTTP.

**Live** sends audio and optional MIDI information to OpenAI and incurs API charges. For the optional launcher, close Cubase and open **Cubase 12 with Astra** from Start. The launcher saves your key for your Windows user. Use only trusted hosts and plug-ins.

[Setup and privacy](https://github.com/astra-listener/realtime-astra-vst/blob/v0.7.0/README.md) · [Test results and remaining checks](https://github.com/astra-listener/realtime-astra-vst/blob/v0.7.0/VERIFICATION.md) · [Project source under AGPLv3](https://github.com/astra-listener/realtime-astra-vst/tree/v0.7.0)

Source downloads are for developers. The separate JUCE archive supplies the exact framework source used for this build.
