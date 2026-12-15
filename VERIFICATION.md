# v0.8.0 Windows prerelease checks · 15 December 2026

The x64 Release bundle reports version 0.8.0 and retains effect ID `ABCDEF019182FAEB506E4C6241734C31`. DLL SHA-256 is `08bec2124c927da7d67c7ca992573cfa53835deff0021659b33e2260f7f48cf5`. The release binary includes the updated companion source link.

- Offline and VST3Bus passed five consecutive Windows runs each. Coverage includes project migration, 48 kHz stereo conversion, phase cancellation, delayed replies, quiet turns, Stop, Finish, fresh starts, transport errors and the spending estimate.
- In the simulated 121-turn run, the request ending at 605 seconds rebuilt the conversation with 545 seconds of audio. The test checked earlier MIDI evidence and replies. This exercises local request construction without paying for a long Live take.
- A separate opt-in check through the integrated C++ transport used three synthetic three-second audio segments without MIDI. The first two replies were deliberately quiet. When asked about the opening in turn three, Astra replied “The opening rose in pitch.” First text took 1.962, 0.861 and 0.947 seconds from dispatch. Estimated total US$0.007976, with no reported cached reads. This establishes short-term recall under direct questioning. It does not measure spontaneous musical insight or predict long-session cost.

- The launcher self-test passed. The isolated installer passed install, reinstall, shortcut, VST3, launcher and uninstall checks and preserved an unrelated file. All six application files extracted from the production installer matched the ZIP byte for byte.

## Remaining manual checks for v0.8

1. Close Cubase, replace the whole bundle, rescan and open a copy of an older project. Verify prompt, MIDI options, schedule, first clip and spending limit. Change settings on two inserts, save and reopen. Neither should start capture.
2. In Mock, try a slow reply, Finish, Stop and a new take. Check uninterrupted monitoring at 44.1 and 48 kHz and confirm the paired phone follows the new take.
3. For a paid test, check the limit first. Try a delicate opening followed by repeated minor triads, a transposed return and a dense climax. Check for accurate comparisons with the opening without coaching. Verify that Stop and a new Start clear earlier context.
4. Only with a suitable budget, measure cost, cache reads, memory and latency across a Live rebuild after ten minutes. Test a network interruption and confirm no automatic retry. Short synthetic tests do not verify either behaviour in Cubase.
5. Test the unsigned production installer on clean Windows, including elevation, Cubase discovery, upgrading v0.7 and uninstall.

# Windows release v0.7.0 · 14 December 2026

The downloadable release adds a source link in the companion and links the MSVC runtime statically. The packaged VST3 DLL SHA-256 is `3af9d899b2e0517aaaebb00acbf5ddd13686e1b906bde2f13aed1abe0716b472`. Use the release checksums for Setup and the ZIP. Earlier hashes below refer to development builds.

- Windows and Linux each passed five consecutive runs of Offline and VST3Bus. The two-screen Chromium test passed. The launcher passed its dummy-key tests.
- An isolated Windows build of the installer passed install, upgrade, shortcuts, key management launcher self-test, VST3 host checks and uninstall, preserving an unrelated file. The six payload files extracted from the production installer matched the ZIP byte for byte.
- Manual checks remain for the unsigned production installer on clean Windows, including UAC, launcher selection with and without a standard Cubase 12 installation, discovery in Cubase, Start menu launch, removal in Installed apps and the physical device checks below. No real key or paid request was used.

# v0.7 verification · 14 December 2026

The [phone and tablet display](README.md#phone-and-tablet-display) is built into the Windows x64 Release VST3. The workspace bundle matched the MSVC output. The manifest reports 0.7.0 with unchanged effect ID `ABCDEF019182FAEB506E4C6241734C31`. DLL SHA-256 is `f67555c005325c77a43a2aca6c319a8de0484f7a3bb8da3abddd0d780cabc4fc`.

## Automated checks

- Offline and VST3Bus passed five consecutive runs each on Windows and Linux. Offline exercises the local server, filtering and link rotation. The Windows editor check starts sharing on loopback, switches tabs and stops sharing without starting capture.
- The [browser test](companion/README.md) decoded the generated QR and connected two Chromium pages to a Linux loopback fixture. It used a scripted take with simulated audio, partial text and a quiet turn. It checked rejected requests, current feedback and history, display controls, recovery after a simulated stream error, reload, stop, clear and disconnection. Captures include 390 × 844 phone, 844 × 390 landscape and 1024 × 768 tablet layouts.
- No paid requests, firewall changes or installation into Cubase were performed.

## Manual checks still needed

1. Install v0.7 in Cubase 12. On trusted Wi-Fi, scan the Companion QR with iPad or iPhone Safari and Android Chrome. Confirm the screen count and check the selected address with VPN or virtual adapters present.
2. Play in Mock for at least 22 seconds. Compare the text and timestamps against Feedback. Rotate the device, try Focus and both themes, and check readability from the bench. Check for audio dropouts while connecting and disconnecting.
3. Briefly disconnect Wi-Fi, then reconnect. Wake a sleeping screen and check it catches up. Stop and clear the take. Confirm a fresh take replaces history without rescanning.
4. Stop sharing, check the old link fails and scan a new code. Close and reopen the editor and reload the project. Confirm sharing stays off.
5. During an authorised Live session, compare the first visible words on both screens, including Finish and quiet turns. Check that adding a screen leaves the request count unchanged. The earlier musical listening checks below also remain open.

# v0.6 verification · 14 December 2026

Windows x64 Release and Linux each passed Offline and VST3Bus five consecutive times. The Windows bundle matched the workspace copy. The manifest reports 0.6.0 and effect ID `ABCDEF019182FAEB506E4C6241734C31`. DLL SHA-256 is `acc6e4b6af3e5775620b3e92c6d15fab6a0c8cbde3dd5c5cddd756c224e34f54`. The build used Mock transport. No paid requests were made.

## Musical Presence

- In a simulated take with a pause at 11 seconds, the 15-second request moved to 12.5 seconds. There was no duplicate at 15 seconds. The next request landed at 20 seconds. This worked with the first reply complete and with it held pending.
- A broad MIDI accent at 12 seconds triggered a 12.5-second window end. The same input on Fixed interval waited until 15 seconds. Tests also covered event priority and expiry, changes in activity and intensity, harmonic movement, transposed phrase matching, cooldown and the two-request limit.
- Windows editor checks covered preset selection, saving and loading its settings and returning to Attentive Companionship. The [Settings capture](docs/screenshots/presence.png) shows the preset in Mock mode.

## Manual checks still needed

1. Close Cubase and replace the complete Astra Listener.vst3 folder with the bundle under `%LOCALAPPDATA%\AstraListener-06-check\build\Listener_artefacts\Release\VST3`. Verify 0.6.0 and recall a v0.5.1 project. Check that its prompt, controls and stopped state survive.
2. Select Musical Presence and use Mock with aligned piano audio and MIDI. Leave Feedback visible while playing. After Stop, look for Event lines in Debug. Check the measured cue against what actually happened, including false alarms. Quiet turns have no visible response time. Save and reopen the project.
3. For an optional paid comparison, replay the same MIDI take with the same prompt and controls, switching only Scheduling between Fixed interval and Musical events. Compare wait, upload, event-to-display timing, busy skips, tokens and estimated cost. Screen-record both passes for timing against the actual notes. Fixed interval has no event detector.
4. Separately compare the listening styles. Check whether the opening semitone shift is acknowledged while fresh, the build into the flying theme feels connected to the arrival, and the G major return is recognised. Count unhelpful pitch names, repeated observations and quiet turns. A trigger cannot establish what the model heard or guarantee a comment.

# v0.5.1 verification · 14 December 2026

Windows x64 Release and Linux each passed Offline and VST3Bus five consecutive times. The Windows bundle matched the workspace copy, with unchanged effect ID `ABCDEF019182FAEB506E4C6241734C31` and DLL SHA-256 `ac4cfc62cc77aecdfbae8b941184ba416d50d3f9a12bd17ba55a0f2974f43909`. No Live requests were made.

## Project settings

Each insert saves its own settings as versioned VST3 state, including the prompt and selected mode. Saving does not interrupt playback or disarm a running session. Loading always stops capture and clears the take. The mode may be Live on reload, which updates the original v0.1 Mock-only reload behaviour. Older releases saved a placeholder byte, so these projects initially use defaults.

- The processor tests cover separate instances, an empty prompt, a long Unicode prompt, disabled MIDI options, stale edits and invalid or old data. The Windows editor tests cover closing and reopening, saving immediately after typing, custom controls, a fresh editor and loading into an open editor.
- BusCheck loads the built VST3, edits the prompt in the host state stream, loads that stream through the exported component and compares the saved bytes.
- A timing check for Fresh after busy previously split 800 frames across callbacks. A worker could see an earlier boundary, so the test now submits one 800-frame callback. Scheduling behaviour is unchanged.

## Manual check in Cubase 12

1. Close Cubase. Replace the complete Astra Listener.vst3 folder with the bundle under `%LOCALAPPDATA%\AstraListener-051-check\build\Listener_artefacts\Release\VST3`. Verify version 0.5.1 in Plug-in Manager.
2. In a test project, add two inserts. Leave one at defaults. On the other, change the window, interval, scheduling, mock scenario and checkboxes. Paste a multiline prompt. Select Live but leave capture stopped. No key or paid request is needed.
3. Save, close and reopen the editor. Check the controls and exact prompt. Make a further settings-only edit, check that Cubase marks the project modified, close the editor, save and quit Cubase.
4. Relaunch and reopen the project. Verify the inserts have distinct settings and both are stopped with empty histories. Verify the edited insert still shows Live. Switch it to Mock before testing Start.

# v0.5 verification · 14 December 2026

Windows x64 Release and Linux passed both CTest targets, Offline and VST3Bus. Both Linux tests also passed five consecutive runs. The Windows bundle in `%LOCALAPPDATA%\AstraListener-05-check\build\Listener_artefacts\Release\VST3` matched the workspace copy. The manifest reports 0.5.0 with the unchanged effect ID `ABCDEF019182FAEB506E4C6241734C31`. Windows DLL SHA-256 is `36db05baeee32bf7b7686b872b346264dc577d3cf778dfe14edde92cf38e3b2a`. No Live requests were made.

## Session memory

The offline tests use MIDI and Mock transport. They check the evidence and outgoing request. They cannot predict whether a listener will mention the right moment or how the response will feel.

- A short sequence of attacks from the opening produced a C# major to C major local triad shift with the change of key explicitly unconfirmed.
- A synthetic six-second build with a broad accent after a gap and a separate 30-second increase in velocity produced intensity clues.
- A synthetic seven-note phrase returned after 75 seconds up a fifth. Another test moved it up a fifth plus an octave, with different accompaniment, timing and intervening music. Both matched. Tests also cover continuous loops, scales, altered rhythm, overlapping requests, bypass resets, MIDI disabled and the default setting.
- The Windows editor test checks the tooltip, disabled states and passing the setting to a session. See [MIDI settings](docs/04-midi.md#session-memory) for the limits of the analysis.

## Outstanding Cubase listening checks

Close Cubase and replace the complete plug-in bundle. Verify the displayed version in Plug-in Manager. Route aligned piano audio and MIDI. Choose Attentive Companionship, Fixed interval, 12-second windows every five seconds. Keep Musical detail unchanged across passes. Enable Session memory for the second pass only.

Use Mock first and select individual turns in Debug. Compare the same performance in Live only if you consent to uploading the excerpts and MIDI summaries and paying for requests. The following E.T. markers are reference video times. Capture time can differ. Keep the expected results out of the prompt.

1. At the opening, check whether the expressive semitone descent comes through alongside the two-against-three texture. A local chord change is useful even when the key estimate stays uncertain.
2. At 02:05–02:11, check whether the tension and release into the flying theme are heard as a single musical gesture. Check for a broad accent or a change in intensity in Debug.
3. At 03:20–03:26, listen for the improvised transition and the theme returning in G major. Allow the next several notes for a possible phrase match. Verify the interval and rhythm against the earlier statement. A transposition by itself cannot establish G major.
4. Check that a repeating accompaniment does not trigger persistent theme claims. Compare quiet turns, repeated comments, feedback latency and input tokens. Stop and restart to verify that the previous take does not carry over.

# v0.4 verification · 13 December 2026

Windows x64 Release, VS 2022 MSVC, JUCE 8.0.8. The bundle at `%LOCALAPPDATA%\AstraListener-04-check\build\Listener_artefacts\Release\VST3\Astra Listener.vst3` matched the workspace build byte for byte. The manifest reports 0.4.0 and the unchanged ID `ABCDEF019182FAEB506E4C6241734C31`. The original DLL SHA-256 was `ac9d935db12d2ca994d2701cce6d3176fb6216c98063e6672c9c4475174f8497`. Installation remains manual.

## Checkbox tooltips · 14 December 2026

The rebuilt Windows DLL has SHA-256 `507630ae373454eac48d94798a6a7291202806f8230889d8a006c444d11d36dc`. Windows and Linux CTest passed 2/2 each. The Windows editor test displayed each tooltip and checked its bounds. All three rendered screenshots were legible. In Cubase, open Settings and hover over Use MIDI, Recent text context and Musical detail for about half a second each. Verify the tips appear and dismiss at your usual display scaling.

## Automated results

- Windows Release CTest passed 2/2 in 2.53 s. Linux Release passed Offline and VST3Bus ten times each. The Windows local benchmark took 11.65 ms median across 11 encodes of the 12 s stereo fixture. Prompt guidance changes affect its payload. This measures encoding only.
- Windows editor tests exercised both presets, retained the tail of an oversized paste, disabled Start and inspected an earlier turn in Debug. Reviewed Windows [Feedback](docs/screenshots/feedback.png), [Settings](docs/screenshots/settings.png) and [Debug](docs/screenshots/debug.png) snapshots. The engine rejects 8,193 characters and passes the full 8,192-character multiline prompt into JSON.
- Mock and injected transports tested Finish with an empty, partial, already submitted or pending window, Stop during Finish, and a simulated upload timestamp. Fixed scheduling still passes the original pressure test. With a held first request, Fresh sent the window ending at 2.1 s after a skip at 2 s. Parallel completed the second first and delivered ordered context to the third. A pause after signal triggered at 3 s instead of the fixed 4 s deadline.
- MIDI fixtures differentiated simultaneous A and E-flat major from successive triads. Independent C major spans established a tonic, one A-flat span preserved the previous centre and repeated B-flat spans changed it. Other tests covered expiry, bass pulse with increasing activity, pedal-held density, key duration, per-turn evidence and Clear. These synthetic cases do not validate the musical accuracy of real replies.

## Outstanding manual checks

1. [Install and route the new build](docs/04-midi.md). Confirm the default is stopped Mock with 2.3, 12 s, 5 s, Fixed interval, MIDI and recent text on, Musical detail off. Check audio continuity at the usual device buffer size, including two pending requests and Stop. Confirm the prompt scrolls from its first line.
2. In Mock, try Delay 13 s with each schedule. Check Debug skip counts and capture bounds. Play a phrase with a pause and try a sustained pedal. Use Finish between deadlines. Check the last window ends at the button press, retains the last comment and disarms. Press Stop during a second trial to check cancellation.
3. In Debug select an earlier turn. Compare the exact note events, possible stacked triads, key estimate and musical detail against the routed MIDI. Check Quiet, Timeout and HTTP 401. Confirm Clear removes the evidence.
4. Optional paid Live trial with permission to share the performance. Keep Feedback visible until the comment arrives. Then compare connect, upload, headers, first body, first text and Feedback for several fast and slow replies. Check one final note against the MIDI event offset plus window start. Record wall time from that note to visible feedback, busy skips, costs and comment frequency. No Live request, account check or Cubase run was performed during this build.
5. For the listening comparison, change one setting per pass. Compare 2.3 and 2.4 on the same E.T. passage, then toggle Musical detail. Check local A-flat colour, unsupported G minor claims, texture and pace. On a separate improvisation compare stacked and successive A and E-flat major. Confirm the language remains expressive. Compare adaptive schedules against Fixed with the same prompt and performance before changing defaults.

## Historical v0.3 verification · 12 December 2026

Windows x64 Release, MSVC and JUCE 8.0.8. The complete bundle at `%LOCALAPPDATA%\AstraListener-03-check\build\Listener_artefacts\Release\VST3\Astra Listener.vst3` matched the workspace build byte for byte at release. The manifest reports 0.3.0 with the original effect ID. The DLL SHA-256 is `b48a20217cc074ad4f2d5741c4cb8877e3e4c07329df12aa966088ee3f9473cd`.

Windows CTest passed 2/2 in 2.50 s. Both Linux tests passed ten consecutive runs. Checks cover the plug-in buses, sample conversion including clipping and non-finite values, Base64 padding, JSON escaping and the existing streaming and MIDI tests. Windows editor checks cover the preset text, timing, MIDI, context and stopped startup. [Feedback](docs/screenshots/feedback.png), [Settings](docs/screenshots/settings.png) and [Debug](docs/screenshots/debug.png) were rendered outside Cubase.

## Local request encoding

Run `build\Release\Offline.exe --benchmark` from the project directory. The fixture uses 12 seconds of 44.1 kHz stereo audio, MIDI evidence and one previous comment. Each result is the median of 11 encodes after one warm-up.

| Release build | Preset baseline | Optimised |
| --- | ---: | ---: |
| Windows x64 | 206.064 ms | 12.598 ms |
| WSL Linux | 112.813 ms | 10.051 ms |

All four runs produced 2,826,707 bytes with JUCE string hash `-2172576232779922790`. This measures local encoding only. The five-second scheduling interval remains unchanged. Network, model response and display times are outside this benchmark.

## Remaining Cubase checks

1. Close Cubase, replace the complete installed bundle using the [installation instructions](README.md), then open a fresh instance. Confirm Stopped, Mock, Attentive Companionship, 12 s window, 5 s interval, MIDI and recent text enabled. Check the prompt scrolls to its opening line.
2. Route the piano and MIDI as described in the [MIDI guide](docs/04-midi.md). In Mock, check for one piano sound, note and pedal evidence, the first result after 12 seconds and subsequent windows every five seconds. Switch views while playing and check Stop.
3. No paid requests were made during verification. For an optional Live comparison, play the same passage with a known modulation at the same sample rate and buffer size. Compare Debug’s encode and end-to-first times across several non-empty comments, excluding quiet or cancelled turns. End-to-first measures arrival of text in the plug-in. Check actual screen responsiveness separately, along with comment frequency, musical specificity and recognition of the key change.

## Historical v0.2 verification · 12 December 2026

Windows 11 x64 Release, MSVC 19.44.35230, JUCE 8.0.8. The Windows build at `%LOCALAPPDATA%\AstraListener-02-check\build` matched the workspace bundle at release. Manifest version 0.2.0 retains the effect ID. DLL SHA-256 is `d496805ebe98b0dc7393961c712ccf9a94c09acca97cdc4af2229f9d29394db8`.

- **Pass** — Windows CTest 2/2 in 6.25 s. WSL Linux Release passed both tests in 2.15 s. BusCheck opens the actual VST3 and activates its default 16-channel event input alongside one audio bus each way. There is no event output.
- **Pass** — Offline injected sample-offset MIDI into the processor at 48 kHz stereo, checked the serialized request, event alignment across overlapping clips, note-off and zero velocity, CC64, carried notes, bypass, reset, disabled and absent MIDI, overflow fallback and bounded payloads. Windows editor tests exercised the opt-in and Debug text at 44.1 kHz.
- **Pass** — Synthetic D major and F minor progressions, a broken D major pattern, uncertain isolated triad and possible 3:2 onset rates. These are controlled fixtures. Accuracy on real performances remains unknown.
- **Regression** — A player-supplied Mock log confirmed MIDI input with 179 attacks and no CC64 events. The old analyser selected G major. A synthetic passage with the same pitch histogram and first twelve triads reproduces the failure. The corrected analyser selects D major, passes all eleven other transpositions and recognises a separate G major progression. The full original MIDI sequence was unavailable.
- **Not run** — [Cubase retest of this fix, pedal and Live comparison](docs/04-midi.md). No paid requests were made for this build. Check for one piano sound, the correct note names and debug evidence, and compare against the known performance. Record sample rate, buffer size, host version, input routing, usage and any misidentification.

## Historical v0.1 verification · 12 December 2026

See [build and installation](README.md) and the [original checklist](docs/03-acceptance.md). The automated host was Offline.exe using the JUCE processor directly. No DAW, device, API key or paid request is required. The tests supply indexed float buffers faster than real time and wait at selected boundaries. They measure sample correctness and state transitions. They cannot establish audible stability or model quality.

## Release artifact

The earlier v0.1 native build is in `%LOCALAPPDATA%\AstraListener-01-check\build`. JUCE generated moduleinfo.json with effect ID ABCDEF019182FAEB506E4C6241734C31. The PE32+ x86-64 DLL exports GetPluginFactory, InitDll and ExitDll. Its SHA-256 is `ad54965ed7bd0e490848f99462cecd215ba5ace36be74b49d81741c42ae55170`.

The updated Feedback, Settings and Debug editor passed the Windows Release offline suite (1/1 in 5.08 s). The Windows test used simulated text, checked default visibility, switched views during capture, retained the last comment after a quiet turn and Stop, and checked Clear. Rendered screenshots were inspected outside Cubase. In Cubase, check readability at the usual display scaling, scroll a long comment and switch views while playing. Verify Stop from Debug and reopen to Feedback.

After adding Musical friend, the Windows Release rebuild passed 1/1 in 3.69 s. The Windows editor test applied both presets, checked the resulting settings and verified that selecting Musical friend did not arm capture. Linux CTest passed in 1.90 s. The new buttons still need a Cubase check.

## Automated checks

| Check | Result | Evidence |
| --- | --- | --- |
| A1 | Pass | Clean configure and build, 1/1 CTest passed in 3.42 s. Windows 11 x64 Release, VS 2022, MSVC 19.44.35230, CMake 3.31.6-msvc6, JUCE 8.0.8. |
| A2 | Pass | 44,100 and 48,000 Hz, each mono and stereo. Stopped, filling, delayed mock and bypass. Checked every output sample and zero reported latency with 0, 1, 17, 97, 191, 256, 513 and 1,024 frame calls. Reviewed the inline processor and Engine::process for fixed storage, lock-free atomics, no waiting, allocation, logging or I/O. |
| A3 | Pass | 35 s of 44.1 kHz mono and 48 kHz stereo. No row at 15 s minus one frame. Decoded actual JSON data URLs, checked RIFF fields and every signed PCM16 sample against the source for [0,15), [10,25), [20,35). Each stereo clip had 720,000 frames per channel, including 240,000 shared frames between neighbours. |
| A4 | Pass | 44.1 kHz mono. W/N of 5/5 and 3/5 gave zero and two seconds of gap. N = 0 rejected. |
| A5 | Pass | 48 kHz stereo. Held transport from frame time 15 s to 28 s, skipped 25 s, then sent [20,35). A 144,000-frame stress call overfilled the two-second ring by 48,000. Three gap skips preceded [3,6). A separate 96,000-frame call selected only the latest one-second clip. |
| A6 | Pass | Byte-split SSE, terminal reconciliation, quiet, missing text, malformed, interrupted, failed and incomplete streams. Timeout, 401, temporary 429 with and without retry delay, quota, unsupported request, access and 503 classification. Six turns per context setting checked the three-observation and 500-character limits. The Windows test also constructed, closed and reopened the editor during a pending request. Restart rejected a late delta and 401. Offline and re-prepare disarmed capture. |
| A7 | Pass | 1,000 input and 200 output including 80 reasoning estimated $0.016. With 100 cached reads and 200 writes the estimate was $0.01564. Missing usage was unknown with partial session coverage. Mock was the only transport used for billing fixtures. |

Supplementary build on WSL Ubuntu 26.04.1, GCC 15.2.0 and CMake 3.31.6 produced a Linux VST3 and passed ten consecutive offline CTest runs. Windows-only editor checks are excluded on Linux.

## Player feedback on the original build

The player confirmed session 2’s descriptions of articulation and balance were accurate. Session 3 produced 30 literal descriptions and one busy skip over 128 seconds with an 8-second window and 4-second interval. No completed turn chose silence.

In session 4 the player found the comments encouraging and relevant. The three replies traced a tentative return of the melody, a pleading quality in the chords, then an expected climax giving way to a quiet ending. The table uses the player’s Live log. First and done are seconds after dispatch.

| Capture seconds | First | Done | Clip end to first | Input / cache writes / output | Est. USD |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0–60 | 4.422 | 4.476 | 5.578 | 1453 / 1258 / 44 | 0.015900 |
| 30–90 | 4.036 | 4.037 | 5.161 | 1507 / 1312 / 30 | 0.015880 |
| 60–120 | 3.798 | 3.835 | 4.920 | 1547 / 1352 / 39 | 0.016640 |

The three turns totalled an estimated $0.048420. The log confirms the timing. Musical friend uses the proposed prompt and context setting, which the log does not record. The experiment changed multiple variables together, so it cannot isolate the effect of prompt or timing.

## Cubase · manual

The original build loaded in Cubase on an output bus. The supplied screenshot shows 44.1 kHz stereo, 57.17 s captured, five correct default Mock windows and zero drops or skips. The ASIO buffer size was not recorded. B1 and B2 below still need their remaining checks. For each run record Cubase version, insert position, rate, ASIO buffer size, mode, W/N, approximate times and observed results. Start with a stable 48 kHz / 256-frame setup if available.

| Check | Result | Exercise |
| --- | --- | --- |
| B1 | Not run | Install and rescan, launch without credentials, insert after the piano, play without recording. Confirm Stopped / Mock, peak response, routing, unchanged sound, no requests and a useful Live missing-key error. |
| B2 | Not run | At defaults play for two minutes in Mock. Compare glitches and host load with bypass. Check clip bounds, replies and costs. Restart with Delay 13 s and check responsiveness, continued capture and busy skips. |
| B3 | Not run | Stop mid-request, restart, close and reopen, save and reload, remove during a delay. Check no stale replies, hangs or re-arming. Verify bypass pauses the sample clock and an offline export disarms without submitting exported audio. |

## C1–C2 · paid check

**C1 · Not run as specified.** The controlled register and articulation comparison remains open. With authorisation, launch Cubase with credentials as in the README. Use only a short original performance. Choose Live, W = 6 s, N = 20 s and context off. Use “Describe the register and articulation you hear in this clip in one sentence.” Start a timer with Start. Play separated low notes during seconds 0–6 and connected sustained high notes during 20–26. Stop after result two or **before second 46**, whichever comes first. Do not repeat a skipped request without separate authorisation.

**C2 · Connection passed.** Live sessions 2 and 4 returned HTTP 200 with visible gpt-6.3-astra replies. For the controlled repeat, collect the following evidence. Before Clear or Start, record the returned model ID, HTTP outcome, clip bounds, payload bytes, dispatch, first text, end-to-first and completion times, visible response, usage, cost coverage and any skips. Check that diagnostics contain no secrets, headers or audio payloads. Preserve inaccurate replies. One visible completed Astra reply to actual Cubase audio establishes connection. Both descriptions must match their respective playing to demonstrate contrast.
