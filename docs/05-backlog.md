# Listening tests and development backlog

Updated 15 December 2026. Checked items have been implemented or verified as described. Live listening and performance comparisons remain separate. The [current behaviour](../README.md) and [verification report](../VERIFICATION.md) describe what has shipped in the build. Update this list with evidence and release versions as work progresses.

## v0.8 continuous listening

- [x] Chain turns including quiet replies, buffer new playing during slow replies and bound the conversation to ten minutes.
- [ ] Compare texture and thematic recall across a whole performance. Measure cache usage, latency and cost through a Live rebuild before recommending long takes.

## v0.7 phone and tablet display

- [x] Add opt-in local sharing, QR pairing and a read-only browser display with adjustable text size, theme and focus mode.
- [ ] Check [real-device pairing, readability and reconnects](../VERIFICATION.md) in Cubase.

## v0.6 Musical Presence

- [x] Add an optional expressive preset and an event-driven schedule. Move requests forward without duplicating their slots. Show event timing in Debug.
- [ ] Compare the same take under fixed and adaptive schedules. Check timeliness, silence, precise harmonic claims and cost against the [manual listening checks](../VERIFICATION.md).

## v0.5 session memory

- [x] Add optional phrase matching across transpositions, local harmonic movement, tonal history and intensity comparisons. Keep the default prompts, schedule and audio payload unchanged.
- [ ] Compare the same take with memory off and on. Check for missed returns, accompaniment mistaken for a theme, false modulations, repetitive feedback, input costs and latency. See the [listening checks](../VERIFICATION.md).

## Working baseline

- [x] Feedback first, with Settings and Debug available separately.
- [x] Synchronised MIDI, pedal and audio evidence.
- [x] Preserve [Attentive Companionship 2.3](../src/Protocol.h) as the default. Use a 12 s window, 5 s interval, MIDI and recent context on. Preserve its warmth, brevity and willingness to stay quiet.
- [x] Faster encoding and display polling. Windows median encoding fell from 206 ms to 12.6 ms. Live logs confirm low encoding times. Perceived delay remains open.

## v0.4 implemented

- [x] Bundle [Musical Flow 2.4](prompts/2.4-musical-flow.txt) as a selectable preset. Keep 2.3 as the default. Revise shared MIDI guidance to remove the extra preference for harmony, distinguish simultaneous layers and treat earlier observations as fallible.
- [x] Raise prompt capacity to 8,192, show a count and keep over-limit pastes editable. Verify the last instruction reaches JSON.
- [x] Record connection, upload, headers, first body, first text and Feedback offsets. Retain bounded per-turn evidence and add a Debug selector.
- [x] Distinguish quiet, pending, busy skips, errors and finishing. Finish waits for pending work and can send one final paid window. Stop remains immediate.
- [x] Test simultaneous versus successive triads and add optional Musical detail. Separate spans supply conservative tonal context and spelling hints. Compare attack rate, sounding density, velocity, range, hold time, onset gaps and bass pulse.
- [x] Keep Fixed interval as default. Add opt-in Fresh after busy, Phrase pauses and Two in flight. Test skipped windows, early dispatch, cancellation and ordered context under reversed response order. See [results and manual checks](../VERIFICATION.md).
- [x] Check fixed reasoning options. The [Astra model reference](https://developers.openai.com/api/docs/models/gpt-6.3-astra) lists low as the minimum. Retain low.

## Listening and measurement still open

- [ ] Compare 2.3 and 2.4 on the same E.T. passage, then change Musical detail alone. Count fresh comments, repetitions, quiet turns and unsupported claims. Check texture, stable tempo under faster subdivisions, emotional direction, A-flat colour and false G minor claims.
- [ ] Preserve the polychord from the player's improvisation. Compare simultaneous and successive examples. Include a genuine modulation to B-flat. Evaluate how often the tonal memory misses a change, including during sparse or chromatic playing. Investigate bass motion and longer cadences if needed.
- [ ] Validate WinHTTP milestones in Live. Compare event-to-comment delays, billing and busy skips across schedules. Verify pause sensitivity, Finish and out-of-order feedback in Cubase. Document any improvement before promoting experiments.
- [ ] Consider smaller audio payloads, mono, resampling or compression only if measured upload delays warrant the fidelity trade-off. Keep full-quality audio for now.

## Evidence from Cubase

| Take | Observation | What to check |
| --- | --- | --- |
| 3, three-second interval | 4 of 15 opportunities skipped while busy. | Shortening the interval can still leave gaps. |
| 4, closing bass octave | Last attack at 133.805 s, dispatch at 137.015 s, first text at 142.939 s. | About 3.21 s before dispatch and 5.92 s after. The log cannot separate network and service time. The next busy skip was a consequence. |
| 5, E.T. | 35 comments, 21 quiet, 2 busy skips and 1 cancellation. All 56 returned HTTP responses were 200. The last request was cancelled after the pedal release. | Distinguish silence, cancellation and billing errors. |
| 5, harmony | 56 of 57 MIDI estimates were uncertain. The player describes C major as home, with local A-flat colour and no G minor at turn 36. | Reproduce without telling the model the piece or key. Only the latest detailed MIDI was retained, so the earlier passage cannot be reconstructed from this log alone. |
| 6, polychord | The player confirmed the A major and E-flat major stack in 6/45 (220–232 s). The key estimate was uncertain. Later, 6/48 shows A3, C#4, E4 beneath G4, Bb4, Eb5, G5 attacked within 17 ms at 240.948–240.965 s. | Preserve recognition of simultaneous triads even when the key is uncertain. Compare with the same chords played in succession. The later MIDI corroborates the voicing, but the exact events from 6/45 are unavailable. |
