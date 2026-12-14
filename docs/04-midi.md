# Astra Listener v0.4 · Audio and MIDI

## First run in Cubase

1. Close Cubase. Copy the entire `Astra Listener.vst3` folder from `%LOCALAPPDATA%\AstraListener-04-check\build\Listener_artefacts\Release\VST3` into `C:\Program Files\Common Files\VST3`, replacing the old copy. The plugin ID is unchanged. Keep backups outside scan paths. Rescan under **Studio → VST Plug-in Manager** and add a fresh insert to the piano channel.
2. Leave the piano instrument and its keyboard input, monitoring and ASIO driver in place. Play a few notes to confirm audio input in Astra.
3. Add a separate **MIDI track**. Set its input to the same keyboard. In its Inspector set **Output Routing** to the **Astra Listener** instance on the piano channel. Enable **Monitor** on this MIDI track and keep the piano playable. The extra track feeds the effect only. Routing it back to the instrument would double the notes. See the [Cubase MIDI-controlled insert routing example](https://forums.steinberg.net/t/midi-gate-routing/920251).
4. With Astra stopped, play D. Check for a brief **MIDI in** label with the note name. Middle C is C4 (MIDI 60) here. Your Cubase octave labels may differ. For existing MIDI playback, place a synchronised copy of the piano part on the extra track and ensure monitoring isn't suppressing playback. A keyboard input alone won't mirror recorded parts.
5. Select **Use MIDI** and **Mock**. Set Window to 15 s and Interval to 15 s. Press **Start** with keys and pedal released. Play four clean block chords in the first 12 seconds, D major, G major, A major, D major. Release between chords. Open **Debug** after 15 processed seconds.
6. Check for 12 attacks with three notes per chord. D–F♯–A, G–B–D, A–C♯–E, D–F♯–A should yield a D major estimate. Try a lone D major chord on a new Start. It should list the triad and leave the key uncertain. Try holding the pedal across a window boundary, and check CC64 and carried notes. Mock replies are canned. **Latest MIDI evidence** is computed from your playing.
7. If no notes arrive, check the destination, keyboard input and track monitoring. Try a fresh insert after rescan if the effect is missing from the MIDI track's outputs. If pitches differ, check MIDI transposition, keyboard splits and instrument tuning. The plugin sees the routed MIDI, which may differ from the rendered instrument. Use a single piano source for the comparison.

## Live comparison · optional and billable

Only proceed with permission to transmit the audio and performance details. Use the [credential instructions](../README.md#start-a-live-session). Opening the editor restores Attentive Companionship with Use MIDI on. Disable it manually for the audio-only comparison. Live Start sends audio and a bounded text description of available MIDI to OpenAI. MIDI adds input tokens. Absence of MIDI does **not** block audio requests. Stop if you want to avoid these charges.

Use the same original MIDI part each time. Set W to 15 s, N to 60 s, disable recent text and use the same instructions on both runs. For example:

> What tonal centre, if any, is supported here? Name one chord relationship that supports it and describe its expressive effect in one or two sentences. Say when the evidence is inconclusive.

Play the progression above without putting the chord names into the prompt. Stop before 75 processed seconds to limit the run to one dispatch. Compare an audio-only run with a MIDI-enabled run. Record the actual answer, observed notes, local estimate, latency and cost. Repeat only if authorised. A correct local estimate and a correct model answer are separate checks. For a more difficult test, change key and compare the two sections separately.

## What the plugin knows

- While stopped or with MIDI disabled, a note-on updates a local activity indicator only. Use MIDI defaults on for Attentive Companionship and Musical Flow and off for the two earlier presets. When enabled, note-on, velocity-zero release, note-off, CC64 sustain and CC120/121/123 resets share the audio sample clock. The plugin accepts 16 channels and produces no MIDI. It opens no devices.
- A fixed FIFO holds 8,192 MIDI events. The worker retains up to 32,768 events for the window, tracking depressed keys and pedal-held notes at its start. Repeated attacks on one channel and pitch share a single held state. Bypass pauses capture and clears carried key state on return. Audio gaps reset MIDI history. MIDI overflow suppresses MIDI evidence for the remainder of that session. Stop and Start to reset.
- The text contains pitch-class counts, estimated key, up to 12 candidate triads, regular onset spacing if present, up to 24 carried states and the latest 96 events with millisecond offsets, note names, attack velocities, releases and pedal values. Events are relative to each clip. The text is visible in Debug. No MIDI file or separate request is created. The audio-only cost check excludes MIDI text. Usage totals include it.
- Major and minor triad candidates use exact pitch-class sets attacked within 65 ms. The key heuristic needs at least nine attacks and five pitch classes. It scores the proportion of out-of-scale attacks and limits the influence of repeated tonic arrivals and possible dominant-to-tonic motion. Consecutive repeats of the same triad count as one arrival. For music without simultaneous triads it can also consider a full scale with a frequent tonic at both boundaries. A weak or ambiguous result is marked uncertain. Enharmonic spelling is conventionalised. These estimates cannot establish a modulation, identify every inversion or reliably analyse dense chromatic music.
- The rhythm check compares regular inter-onset spacing below and above middle C, grouping near-simultaneous attacks. A possible 3:2 rate ratio does not establish hands, beat, metre or intent. The analysis assumes aligned MIDI and audio routing and does not compensate for additional instrument or effects latency.

## Musical detail

This optional Settings control needs Use MIDI. It compares the two halves of a window by attacks per second, peak sounding notes including pedal, pitch range, mean attack velocity, mean measured key hold, longest gap between attacks including boundaries and regular bass onset spacing. Key holds use releases with a known attack in the clip. A gap between attacks can contain sustained sound. A steady bass subdivision is a clue to pace, not a beat or tempo measurement.

The tonal estimate uses separate six-second spans of up to 4,096 attacks. Two consecutive spans must agree before it reports an earlier tonal centre, with a spelling hint for common key signatures. Contrasting evidence marks the current centre unconfirmed. Unsupported history expires after roughly 36 seconds. Gaps, bypass resets and new sessions clear this memory. It is independent of Recent text context. Sparse or chromatic passages may give no estimate. This is a heuristic and cannot guarantee accurate chord names.

With or without Musical detail, MIDI guidance can report the latest potential triad stack. It looks for six distinct pitch classes attacked within 65 ms, with a lower and an upper triad. Try A3, C#4, E4 under G4, Bb4, Eb5, G5 together, then in separate clips play the two triads in succession. An uncertain key still permits a clear local observation. In Debug, select the relevant turn to check the evidence.

## Session memory

In **Settings**, enable **Use MIDI** and **Session memory** before starting. This experiment defaults off. It works independently of **Musical detail** and **Recent text context**. Try the default 12-second window and five-second interval. In Mock, inspect a turn in **Debug** to see the clues. Mock replies are scripted.

The plug-in follows incoming notes once on the capture worker, even when requests overlap or skip a deadline. Each request gets a snapshot up to its own clip end. In Live these additional text clues and instructions cost input tokens. There are no additional requests or audio uploads. The instructions invite a brief observation about a convincing return, arrival or transition and how the pianist shaped it. Silence remains an option.

- **Phrase returns.** After grouping attacks within 55 ms, compare seven-note upper contours, including separate passes for prominent notes and notes at or above middle C. Require the same signed intervals, similar relative timing, both directions of movement and at least four pitch classes. The nearest match must end at least 15 seconds before the new figure starts. A shift by a fifth describes the figure, and cannot by itself identify the new key. Repeated accompaniment can match. Ornamentation, inner melodies and changes of voicing can obscure a return.
- **Harmonic movement.** A short passage dominated by a triad with root support in its lower octave can suggest a local colour change. This can catch broken chords. The last four distinct consecutive estimates from the separate six-second spans above supply longer tonal context. Treat these as history, especially when the current key is uncertain.
- **Intensity.** Compare velocity and attack counts across thirds of 30, 12 or 6 seconds. A broad accented chord after a gap or a new peak in combined velocity, spread and note count can flag an arrival. Slower playing, added voices and changes of touch can all affect these numbers. Listen to the audio to judge their effect.

The worker keeps up to 4,096 patterns and up to 4,096 attacks from the last 30 seconds. Older patterns eventually drop out in busy playing. New takes, audio gaps and resuming from bypass reset the analysis. Stop discards the active memory. Turn snapshots remain visible until Clear or the next Start. MIDI overflow disables evidence for the remainder of the take.
