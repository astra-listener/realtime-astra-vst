# Astra Listener

> “Any sufficiently advanced technology is indistinguishable from magic.”
>
> — Arthur C. Clarke

**An AI musical companion for your DAW.**

Astra Listener is a VST3 plug-in that listens as you play piano and occasionally offers a short written observation. It might pick out an inner voice, notice how you stretch a phrase, or catch two harmonies colliding. You can keep playing without exporting a take, loading a score or asking a question.

**v0.7.0 · Experimental · Windows x64**

[**Download the Windows installer**](https://github.com/astra-listener/realtime-astra-vst/releases/download/v0.7.0/Astra-Listener-0.7.0-Windows-x64-Setup.exe) · [Manual ZIP](https://github.com/astra-listener/realtime-astra-vst/releases/download/v0.7.0/Astra-Listener-0.7.0-Windows-x64.zip) · [Release notes and checksums](https://github.com/astra-listener/realtime-astra-vst/releases/tag/v0.7.0)

[Get started](#get-started-in-cubase) · [Phone and tablet](#phone-and-tablet-display) · [Live setup](#start-a-live-session) · [Cost and privacy](#cost-and-privacy) · [Build and test](#build-and-test) · [Roadmap](docs/05-backlog.md) · [Contribute](#contribute)

![Astra Listener in Mock mode with a large current observation and two earlier comments](docs/screenshots/feedback.png)

*The Feedback view in offline Mock mode. The examples below came from Live sessions.*

## What it sounds like to have someone listening

During a piano improvisation, Astra first noticed a jump from E-flat major to A major. A little later the pianist played both triads together, a transposition of the Petrushka chord. Astra caught the difference.

> Oh, now you’ve put A major and E-flat major on top of each other! What a glorious crunch.

In a quieter passage, it followed the shape of a phrase.

> I thought those chords were going to carry you into something quite grand, and then the whole thing just melted away. There’s such a lonely sweetness to those last few notes.

Sometimes the most useful observation is about the playing itself.

> There’s a lovely rhythmic freedom in that quick treble flourish. You let it spill over the bass change without disturbing the pulse underneath.

These are selected moments from development sessions. Astra also gets things wrong. In one take it confidently described a shift to G minor that the pianist confirmed never happened. [Listening notes and test cases](docs/05-backlog.md#evidence-from-cubase)

## What’s new since v0.4

Try **[Musical Presence](docs/screenshots/presence.png)**. Play a phrase, take it somewhere else, then bring it back in another key. Astra looks for the return and listens for how you shape the arrival.

- **v0.7** brings [live feedback to your music stand](#phone-and-tablet-display). Scan a QR code in the plug-in to follow along in a browser.
- **v0.6** uses 10-second clips for Musical Presence. In Debug, look for **Event** to see what prompted an early request and the estimated delay until feedback appeared. Attentive Companionship remains the default.
- **v0.5.1** added [per-insert project settings](#saving-a-cubase-project), including custom prompts. If you’re upgrading from an older version, configure each insert once and save your project again. Capture always starts stopped.
- **v0.5** added [Session memory](docs/04-midi.md#session-memory). Musical Presence enables it automatically. Route MIDI from your piano to give Astra clues about returning phrases and changes in harmony.

On Windows, the optional [Cubase launcher](tools/windows/README.md) can remember your API key between sessions. In the plug-in, hover over any of the four checkboxes for a quick explanation.

## How it works

```mermaid
flowchart LR
    Piano["Piano audio"] --> Insert["Astra Listener"]
    Insert --> Output["Unchanged audio to your mix"]
    MIDI["Optional MIDI track"] --> Insert
    Insert --> Clip["Overlapping audio clips + musical context"]
    Clip -->|Mock| Local["Offline simulation"]
    Clip -->|Live| API["OpenAI GPT-6.3 Astra"]
    Local --> View["Feedback in the plug-in"]
    API --> View
```

At the default settings, Astra hears the last **12 seconds** of playing every **5 seconds**. Overlap gives it a chance to hear how a phrase develops. It can also see up to three recent comments. When it chooses silence, the previous observation stays on screen.

- **Audio** comes from the channel you choose. Keep your instrument, ASIO driver and monitoring setup.
- **Optional MIDI** adds note, velocity, timing and pedal information. Turn on [Musical detail](docs/04-midi.md#musical-detail) to compare texture, register, articulation and rhythmic activity across a phrase.
- **[Session memory](docs/04-midi.md#session-memory)** looks for a returning phrase even in another register or key. It can also flag a long build, an emphatic arrival or a shift in harmonic colour. Enable it in Settings with Use MIDI. It starts off.
- **Feedback** keeps the latest comment prominent. [Settings](docs/screenshots/settings.png) lets you change the listening style. [Debug](docs/screenshots/debug.png) shows the evidence, timing and estimated cost for each turn.

## Get started in Cubase

Close Cubase and other audio hosts. Choose **one** download from the [Windows release](https://github.com/astra-listener/realtime-astra-vst/releases/tag/v0.7.0). No compiler or API key is needed to try Mock. The binaries are unsigned, so Windows may show an unknown publisher warning. Check the download with `Get-FileHash` in PowerShell against `SHA256SUMS.txt` on the release page.

- **Installer** — Run Setup and approve the administrator prompt. It installs the VST3 for all users. With Cubase 12 in its standard location, you can include **Cubase 12 with Astra** and **Manage Astra API Key** in the Start menu. Cubase itself is separate.
- **ZIP** — Extract the archive and copy the entire `Astra Listener.vst3` folder, including `Contents`, to `C:\Program Files\Common Files\VST3\`. Keep the optional `AstraLauncher.exe` outside the plug-in folder.

Keep one copy of the plug-in in the scan paths. To uninstall, close your hosts and remove **Astra Listener** in Windows Installed apps, or delete the files you copied manually. Saved keys remain until you [forget them](tools/windows/README.md).

1. **Open Cubase.** For Mock, use your usual Cubase shortcut.
2. **Find it in Cubase.** Open **Studio → VST Plug-in Manager → Rescan All**. Search VST Effects for **Astra Listener** by Piano Lab. If it’s missing, check the blocklist and [Cubase 12 toolbar reference](https://archive.steinberg.help/cubase_ai/v12/en/Cubase_AI_12_Operation_Manual_en.pdf#page=470).
3. **Choose what Astra hears.** Add it as an insert on the piano’s audio channel after the instrument. Use Stereo Out only if you want it to hear the whole mix. Play a few notes and check the input meter.
4. **Route MIDI if you want it.** Follow the [Cubase MIDI guide](docs/04-midi.md) and watch for the note indicator. For audio alone, untick **Use MIDI**. Missing MIDI does not prevent audio capture.
5. **Start in Mock.** Press **Start** and play for 12 seconds. Expect a simulated comment, then another opportunity at 17 and 22 seconds. Choose **Quiet** or **Delay 13 s** in Settings to see how silence and slow responses look.

To hear what Astra makes of your playing, read [Cost and privacy](#cost-and-privacy), then [launch Cubase with your API key](#start-a-live-session). Select **Live** and press **Start**. Try playing the same passage twice, bringing out a different voice the second time. See whether Astra notices without being told.

### Phone and tablet display

Prop your phone or tablet on the music stand. The VST3 serves the display itself, so there’s no separate app to install or server to launch.

1. Connect the phone or tablet to the same trusted home network as the Cubase PC. The PC can use Ethernet.
2. Open **Companion** in Astra Listener. Select the PC’s Wi-Fi or Ethernet address and click **Start sharing**. If Windows asks, allow Cubase on **Private** networks only.
3. Scan the QR code with the device camera and open the link in the browser. **Copy link** also works. The address alone omits the pairing token. Check the connected screen count in the plug-in.
4. Keep the editor open. You can switch back to **Feedback**. Press **Start** in **Mock** for a free test, or join a take already in progress. Quiet turns leave the last observation in place.

<img src="docs/screenshots/tablet.png" width="72%" alt="Tablet showing the current simulated observation above two earlier comments"> <img src="docs/screenshots/phone.png" width="25%" alt="The same simulated take on a phone">

Tap **A−** or **A+** to adjust type size, the sun to change theme or the corners to hide history. For a long take, temporarily extend your device’s screen timeout. The page reconnects after a brief interruption while sharing stays on.

**Stop** ends the take and leaves the display paired. **Clear** removes the comments. **Stop sharing** in the **Sharing on** tab disconnects viewers and revokes the link. Closing the editor also ends sharing. Scan the new code next time.

**Privacy.** Sharing starts off. Anyone on the network with the link can see up to six recent comments, their time ranges, mode and listening status. Local HTTP is unencrypted. Keep the QR code out of public recordings. The companion receives no audio, MIDI data, prompts or API keys. It cannot control Cubase or start a paid request.

**Trouble connecting?** Avoid guest Wi-Fi, VPN and virtual adapters. `127.0.0.1` works only on the PC. Stop sharing, choose the correct network, restart sharing and rescan. Check whether the router isolates wireless clients. Leave the firewall enabled.

### Ending a take

| Control | What happens |
| --- | --- |
| **Finish** | Freezes capture, waits for outstanding replies and can send one final clip if there’s new audio. Live may charge for that clip. Keep the editor open until it says Stopped. |
| **Stop** | Cancels pending work immediately and keeps existing results. Audio already transmitted cannot be recalled. Closing the editor also stops capture. |
| **Clear** | Discards the session while stopped. Starting another session also clears the previous one. |

### Saving a Cubase project

Each insert remembers its own preset, full instructions, interval, window, scheduling, Mock or Live selection, Mock response and all four checkboxes. **Save the project as usual.** You can close and reopen the editor without losing changes. You don't need to press Start to save them.

Reopening a project always leaves capture stopped, even if Live was selected. Press Start explicitly to begin a new take. Projects saved before v0.5.1 have no stored settings. Set them once and save again.

To uninstall, remove the insert, close Cubase, remove the copied bundle and rescan.

## Cost and privacy

**Mock runs locally. Live sends audio to OpenAI and incurs API charges.** Selecting Live alone sends nothing. With MIDI enabled, requests can include a text summary of notes, velocities, pedal events and musical estimates. Session memory can add clues from earlier in the same take, increasing input tokens without sending extra audio. Recent text context adds previous observations. Only share performances you have permission to transmit.

Astra keeps up to 200 turns in memory. It saves your prompt as plain text in the project. Check it before sharing a project or preset. Astra excludes the API key, recorded audio, MIDI evidence, session memory contents, replies and costs from its saved settings. Live requests set `store: false`. See [OpenAI’s API data controls](https://platform.openai.com/docs/guides/your-data) for service-side handling.

At the default fixed interval, up to **12 requests per minute** can be billed, including quiet replies. One five-minute development take with MIDI produced 35 comments and 21 quiet replies, with an **estimated cost of US$1.05** for the completed requests. One cancelled request had unknown usage. Your cost depends on the settings, performance, token usage and pricing.

The footer shows a running estimate. **Partial** means some usage is unknown. Check [API billing](https://platform.openai.com/settings/organization/billing/overview) for your account and [model pricing](https://developers.openai.com/api/docs/models/gpt-6.3-astra) before a long session.

### Start a Live session

Confirm your API project has billing and access to `gpt-6.3-astra`. Close all Cubase instances. Choose how to provide your [API key](https://platform.openai.com/api-keys).

**Remember the key on Windows.** Open **Cubase 12 with Astra** from the Start menu or run the extracted ZIP’s `AstraLauncher.exe`. Paste the key into the masked dialog on first launch. Windows encrypts the saved key for your user account. Use **Manage Astra API Key** in the Start menu to replace or forget it. See the [launcher guide](tools/windows/README.md) for other Cubase paths, security considerations and removal.

**One session without saving the key.** Open PowerShell, adjust the executable path if needed and run the following block. Paste your key when prompted.

```powershell
$key = Read-Host "OpenAI API key" -AsSecureString
try {
    $env:OPENAI_API_KEY = [System.Net.NetworkCredential]::new("", $key).Password
    Start-Process "C:\Program Files\Steinberg\Cubase 12\Cubase12.exe"
} finally {
    Remove-Item Env:OPENAI_API_KEY -ErrorAction SilentlyContinue
    $key.Dispose()
}
```

The key stays out of your command history. Cubase inherits it when launched, and the script removes it from the shell afterwards. Use a fresh PowerShell session and a trusted host and plug-ins. Other code in the Cubase process can read its environment. Exit Cubase to end its access to the inherited key.

For a short paid test, select **Fixed interval**, set **Window** to 12 seconds and **Interval** to 60 seconds, start Live and press **Stop** after the first reply, before 72 seconds of capture. Look for HTTP 200 and usage in Debug. See the [verification report](VERIFICATION.md) for detailed checks.

## Choose a listening style

| Preset | Musical focus | Window / interval | MIDI |
| --- | --- | --- | --- |
| [Attentive Companionship 2.3](src/Protocol.h) · default | Performance, expression and significant harmonic changes | 12 s / 5 s | On |
| [Musical Presence](docs/screenshots/presence.png) | Expressive impact, the larger arc and fresh musical events | 10 s / 5 s target | On |
| [Musical Flow 2.4](docs/prompts/2.4-musical-flow.txt) | Texture, pace, rhythmic energy and contrast | 12 s / 5 s | On |
| Musical friend | Emotional response over a longer passage | 60 s / 30 s | Off |
| Original | One brief, specific observation | 15 s / 10 s | Off |

Choose a preset while stopped. It replaces your edited prompt, timing and MIDI choice, and enables recent text context. Mode, Musical detail and previous results stay unchanged. Press Start separately.

**Try Musical Presence** for less emphasis on naming notes and chords. The prompt asks for a brief reaction about every 10–15 seconds, leaving space for silence or an exceptional moment. This is guidance, so the actual frequency varies. The preset enables Session memory and the Musical events schedule. Choosing an older preset while Musical events is selected restores Fixed interval and turns Session memory off. You can change these controls independently afterwards. Both MIDI analysis options require Use MIDI.

You can edit the instructions up to 8,192 characters. Longer pastes remain editable with Start disabled. Window and interval each range from 1 to 60 seconds. Both 2.3 and 2.4 mention a five-second interval in the prompt, so update that line if you change the cadence.

## Limitations and roadmap

**Timing.** Musical Presence listens for cues such as a sudden accent or a pause. By default, it waits for 10 seconds of music before the first request. After that, it can send the next clip up to 2.5 seconds early. The following request stays on its original schedule, so the gap afterwards can be longer. Upload and model response time still vary. Astra may also let a moment pass in silence.

**Musical accuracy.** A passing chord can sound like a key change, and a rest can sound like the end of a phrase. MIDI helps check pitches, but it can’t tell which hand played them. Session memory can help Astra recognise a returning theme, though a repeated accompaniment can also look like a match.

### What we’re testing next

- **Timing and cost.** Replay the same take with Musical Presence and change only the schedule between **Musical events** and **Fixed interval**. Check whether comments land closer to the phrase that prompted them and how much each pass costs.
- **Musical context.** Test whether Session memory picks up a theme returning in a new key and distinguishes a brief change of colour from a modulation.
- **At the piano.** Check the [companion display](#phone-and-tablet-display) on iPad and Android for readability from the bench, how closely it follows the plug-in and how it recovers after the screen sleeps.

See the [development backlog](docs/05-backlog.md) for listening examples and the [verification report](VERIFICATION.md) for automated results and manual checks.

<details>
<summary>Experimental schedules and latency diagnostics</summary>

Choose one schedule in Settings. All start with a full window. Live bills requests even when the answer is quiet. An earlier or concurrent request may increase spend.

| Schedule | What happens |
| --- | --- |
| Fixed interval (default) | One request at a time. Skip busy deadlines and keep the original grid. |
| Fresh after busy | After a busy skip, send the latest window on fresh audio when free. Count the next interval from there. |
| Phrase pauses | Also allow an early window after half a second below 0.003 peak amplitude following sound, once two thirds of an interval has passed. A five-second interval can reach about 18 requests/min instead of 12. Sustain and room noise affect triggering. |
| Two in flight | Keep the grid and permit a second request while the first is pending. Skip if both are busy. Each request only sees completed context when scheduled. Comments stay in capture order even if replies arrive out of order. |
| Musical events | Listen on the regular schedule and bring a slot forward by up to half the interval, capped at three seconds. Up to two requests can overlap. |

Musical events checks changes in audio level and pauses every quarter second. With MIDI it also checks velocity and changes in note activity. Session memory adds local harmonic movement, broad accents and possible returning phrases. An early request needs a full window and at least half a second of playing time after the detected cue. Cues expire after 2.5 seconds. A normal deadline can arrive sooner. Each request highlights the fresh part of the clip and asks for restraint when recent text context includes a comment from the last ten seconds.

For example, a pause at 11 seconds can move the 15-second request to 12.5 seconds. The next regular request stays at 20 seconds. The target remains 12 requests per minute at a five-second interval, though individual minutes may vary. Fewer busy skips can mean more billed requests.

**Debug** shows the local event, its estimated capture time, the wait for clip end, how early the request was scheduled and the estimated time to visible Feedback. This estimate adds processed audio time before clip end to wall time from clip end to display. The cue may be detected after the original musical onset. It cannot establish which event a reply refers to. A quiet or undisplayed reply has no display time.

In **Debug** choose a turn from **All turns** to see the actual MIDI evidence sent for that window. Stop and inspect before clearing or restarting. The last 200 rows stay in memory. To diagnose a slow comment, compare clip end to send, upload completion, headers, first body data, first text and Feedback. Network and Feedback times are offsets from dispatch in seconds. Subtract adjacent offsets to estimate each stage. The upload offset includes connection setup. The WinHTTP milestones cannot isolate server inference from network transit. Feedback records when the editor first assigns the observation to the main text box. Switching back later can inflate it. Mock has no network timings.

</details>

## Build and test

The v0.7 Windows and Linux builds each passed five consecutive runs of both automated tests. These checks cover the processor and the exported VST3, including project state and the local companion server. See the [companion developer guide](companion/README.md) for the separate browser test. The [verification report](VERIFICATION.md) lists the remaining Cubase listening tests.

The tested Windows toolchain is Windows 11 x64, Visual Studio 2022 Build Tools 17.14.46 with Desktop development with C++, MSVC v143 14.44.35207 (compiler 19.44.35230), Windows SDK 10.0.26100.0 and bundled CMake 3.31.6-msvc6. Use the x64 Native Tools Command Prompt for VS 2022 in a fresh Windows checkout on a short local path. If copying from WSL, include `CMakeLists.txt`, `src`, `tests`, `companion/dist` and `docs/prompts`. CMake embeds the Musical Flow preset at configure time. Configure needs Internet access for the SHA-256-pinned JUCE 8.0.8 archive. JUCE includes the VST3 SDK. No other SDK, package manager or API key is needed.

Run these commands from the repository root.

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
```

The **entire bundle** is `build\Listener_artefacts\Release\VST3\Astra Listener.vst3`. The processor test executable is `build\Release\Offline.exe`. CTest also runs BusCheck on the compiled effect. Run Offline.exe directly for individual check output. Run `build\Release\Offline.exe --benchmark` to time local encoding with no network or API key. To rerun from scratch choose a new empty build path in all three commands. No target installs the plugin. The effect ID is `ABCDEF019182FAEB506E4C6241734C31` (manufacturer PnLb, plugin AsL1).

Use matched mono or stereo buses with 32-bit float processing. The offline suite covers 44.1 and 48 kHz. Linux builds support offline testing. Live uses Windows WinHTTP.

[Product vision](docs/01-product-vision.md) · [Original specification](docs/02-prototype-spec.md) · [Acceptance checks](docs/03-acceptance.md) · [Build and test results](VERIFICATION.md)

<details>
<summary>Implementation notes and cost calculations</summary>

The [Responses request](src/Protocol.cpp) uses inline WAV [audio input](https://developers.openai.com/api/docs/guides/audio-understanding), fixed low reasoning effort, [streamed output](https://developers.openai.com/api/docs/guides/streaming-responses) and a 512-token output cap including reasoning. There is no fallback model or transcription path.

C++20 and JUCE provide the VST3 wrapper, stock controls, JSON and base64. WinHTTP uses Windows TLS and asynchronous cancellation without a separate service. Live is Windows-only. The mock replaces only the transport. Neither path opens a device or writes clips to disk.

- The host supplies the float buffers. The callback reads them in place, updates peak and publishes indexed frames into a preallocated two-second SPSC FIFO. A worker maintains a rolling window. Two sleeping request workers share a bounded queue. Two in flight and Musical events admit two simultaneous snapshots. The editor checks for new text every 20 ms, refreshes other status approximately every 100 ms and retains up to 200 turns. Workers never access the editor directly.
- Session time counts supplied real-time frames including silence, independent of tempo or transport loops. Bypass pauses capture. Offline processing and re-preparation disarm it. A gap clears history. Scheduled capture requires a full refill. Finish can use the contiguous tail. Late, busy, gap and cooldown skips have separate rows. There is no backlog or retry of the same clip.
- Rows show mode, session/turn, half-open capture bounds, result, HTTP status, returned model and JSON bytes. Encode time excludes capture. Sent is monotonic wall time since Start. First and done are relative to dispatch. End to first uses the callback timestamp of the block containing the clip end, with block-level precision. First measures arrival of the first text delta (including quiet markers), falling back to completion when only a final answer arrives. A question mark means unavailable.
- Only successful observations enter context, at most three of up to 500 characters each. Quiet is visible but excluded. Overlap tracks the last successful window even across skips and with text context disabled. No earlier audio is attached separately.
- WinHTTP has a 10-second connect timeout and 45-second operation deadline. Stop invalidates the generation immediately. Teardown waits for the [final WinHTTP callback](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpclosehandle) before releasing buffers. Temporary 429 responses respect Retry-After or use 30 seconds. Other transient errors wait for a future turn. Rejected requests, credentials, access or quota require a new Start after correction.

### Estimates

The estimator in `Usage::estimate` assumes USD 8 for ordinary input, 0.40 for cached reads, 10 for cache writes (30 minutes) and 40 for output, each per million tokens. No extended retention is requested. Subtract identifiable read and write subsets before charging ordinary input. Absent cache counts imply no reported activity. Reasoning is included in output and audio is included in total input. Missing totals, inconsistent subsets and unsupported long context give unknown cost. The session total sums known estimates and marks gaps in coverage as partial, including failed or cancelled dispatches. Mock and Live never share a session.

The separate audio-only estimate uses 20 billed tokens/s × USD 8 per million × seconds dispatched, counting overlaps and excluding skips. A 15 s clip is USD 0.0024, or USD 0.864/hour at six per minute. This sanity check assumes dispatched clips were received even if interrupted. It is never added to the usage estimate.

</details>

## Contribute

Musicians can help by sharing a moment Astra caught or missed. [Open an issue](https://github.com/astra-listener/realtime-astra-vst/issues) with your host, plug-in version, preset, timing settings, whether MIDI was routed, what you played and what Astra said. A few bars described in words are enough. Check any screenshots or Debug excerpts for personal details before posting.

Developers can start with the [listening tests and backlog](docs/05-backlog.md). Two useful questions are whether the plug-in mistakes repeated accompaniment for a returning theme and whether early requests make feedback feel more timely. For a pull request, describe the behaviour you changed and include the [offline test results](#build-and-test). Mock works without an API key.

## Licence

Astra Listener is free software under the [GNU Affero General Public License version 3 only](LICENSE), without warranty. Third-party components retain their own licences. This build uses [JUCE 8.0.8](https://github.com/juce-framework/JUCE/blob/8.0.8/LICENSE.md) under AGPLv3 and the bundled VST3 SDK under GPLv3. See the [release build guide](tools/release/README.md) and the notices included in each download.
