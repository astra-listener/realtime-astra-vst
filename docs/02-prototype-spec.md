# VST3 listening prototype

**Implementation specification · v0.1 · Windows 11 x64 · Cubase**

Read [product intent](01-product-vision.md) and [acceptance checks](03-acceptance.md). Implement a narrow end-to-end path from a Cubase insert to a visible Astra reply. Keep the real and simulated paths identical up to the HTTP transport. Label all simulated output.

## 1. Deliverables and build

- Inspect the repository and its instructions first. Reuse compatible tooling. For an empty project, use C++20, CMake, MSVC and a pinned JUCE release with VST3 support. A minimal stock editor is sufficient. Keep analysis logic independent of GUI classes. No commitment to a production renderer.
- Produce a Windows x64 VST3 audio effect with a stable plugin ID, a small automated test target and a README. Include exact prerequisite versions, clean configure/build/test commands, output bundle path, manual installation, Cubase rescan and removal instructions. No automatic installation into system directories.
- Document the dependency choices, how to launch Cubase with credentials, where to insert the effect and how to reproduce both tests. Include a short report of actual results and outstanding host checks.
- Keep everything in the plugin for now. Use the host's audio buffers. Do not open an ASIO device, system microphone, loopback driver or separate service.

## 2. Operator workflow

1. Insert after the piano instrument or on Stereo Out. The plugin hears only the signal at that point in the chain. It passes the signal through even when unconfigured.
2. Start in **Stopped / Mock** on instantiation and project reload. Show the input peak, routing, sample rate and mode. In Live, display “Start sends audio from this insert to OpenAI and may incur API charges.” Require an explicit Start each session. No requests on scan, load or editor open.
3. Start clears previous audio, context and session counters. Display Filling until a full window exists. Continue capture during requests. The console shows one row per scheduled turn and a distinct result for skips, errors and quiet replies.
4. Stop disarms immediately, cancels outstanding work where possible and discards late completions. Already transmitted audio cannot be recalled. Retain the local results for inspection until Clear or the next Start. Closing the editor also stops the experiment to prevent invisible billing. Reopening never re-arms.

### Controls

| Control | Default | Behaviour |
| --- | --- | --- |
| Mode | Mock | Live requires a process environment variable named OPENAI_API_KEY. Missing key blocks Live only. |
| Interval N | 10 s | Whole seconds, 1–60. |
| Window W | 15 s | Whole seconds, 1–60. Independent of N. |
| Recent text context | On | Previous three successful observations, at most 500 characters each, with capture times. |
| Instructions | Editable default below | Limit to 2,000 characters. |
| Reasoning effort | low | Fixed initially. Verify support for the selected model at build time. |
| Start / Stop / Clear | Stopped | Clear available while stopped. Keep configuration editable only while stopped. |

Show overlap as max(0, W − N) and gaps as max(0, N − W). Show projected requests per minute. Reject invalid values before starting. Do not persist session data or credentials in project state.

## 3. Audio and scheduling contract

**Audio callback.** Support matched mono and stereo layouts, at least float32 at 44.1 and 48 kHz, variable block sizes and zero-frame calls. Declare only supported precisions and layouts. Leave input samples untouched in place or copy exactly to separate outputs. Report zero added samples of latency. No monitoring return from the model.

**Thread boundary.** Preallocate a bounded single-producer/single-consumer FIFO during preparation. Publish frames, sequence positions and peak telemetry without waiting. Keep heap allocation, locks, HTTP, encoding, UI calls, file access and formatted logging off the audio thread. Use a consumer worker to drain into a W-second rolling history. Hand immutable snapshots to a separate request worker so HTTP never blocks capture. Bound all queues and console history (e.g. 200 rows). Do not post unbounded GUI events.

**Clock.** Count processed real-time sample frames since arming, independent of playhead and project tempo. A stopped transport can still deliver live instrument audio. Count silence if the host processes it. When callbacks cease, no new windows accrue. Skip non-real-time rendering and bypass. A transport loop alone does not reset the capture clock. Exclude offline export from uploads and disarm on entering offline processing or re-preparation. Do not call blocking teardown from the callback.

**Windows.** At sample rate R, turn k starting at zero contains frames [kNR, (kN + W)R). Split logically at boundaries even when a callback straddles them. For defaults the first three clips cover [0,15), [10,25), [20,35) seconds. At 48 kHz each has 720,000 frames per channel. No initial padding. No automatic silence filtering in this experiment.

**Backpressure.** Allow one request in flight per instance, including encoding. At a busy deadline, record skipped_busy and advance the clock. Never queue a backlog or replay missed turns. If the consumer falls behind across several deadlines, keep only the latest eligible window and count misses. On FIFO overflow mark a gap, discard discontinuous history and refill a complete window. Record dropped frames and new boundaries. Never stall playback.

**Lifecycle.** Use session generation IDs to ignore stale results. Workers own their data independently of the editor. Cancel network operations with bounded timeouts and join workers safely on destruction away from the audio callback. Never allow a worker to access an unloaded plugin, freed editor or buffers replaced during re-preparation.

## 4. Astra request

Encode the snapshot off-thread as interleaved PCM16 WAV, retaining host rate and channels. Clamp only the analysis copy. Send directly over TLS to `POST https://api.openai.com/v1/responses` with Bearer authentication and JSON. Use inline base64 with the WAV media type. No disk export or separate Files API call. This is a sequence of Responses requests, not a live audio socket.

Example body with placeholders replaced by a JSON serializer:

```json
{
  "model": "gpt-6.3-astra",
  "store": false,
  "stream": true,
  "reasoning": { "effort": "low" },
  "max_output_tokens": 512,
  "instructions": "<operator instructions>",
  "input": [{
    "role": "user",
    "content": [
      { "type": "input_text", "text": "<window times, overlap, recent observations>" },
      { "type": "input_audio", "audio_url": "data:audio/wav;base64,<WAV bytes in base64>" }
    ]
  }]
}
```

Verify current model access, request shape and supported options before the live smoke test. Surface incompatibility explicitly. Never silently substitute transcription, another model or previously recorded replies. The output cap includes reasoning. Mark truncated turns incomplete.

**Default instructions**

> Listen to this piano performance. Make at most one short, specific observation about what you hear, such as voicing, articulation, timing or dynamics. Prefer new material. Earlier observations are context, not evidence of what you hear now. Avoid repeating remarks about overlapping audio. Allow for deliberate rubato. Do not invent a score, fingering or intent. If there is nothing useful to add, reply exactly [QUIET].

Include actual start/end times and overlap with the last successfully analysed clip, accounting for skips. Distinguish capture time from project position. Send no previous audio, response chain or unbounded transcript. Context Off omits prior observations. Keep [QUIET] visible in diagnostics but out of subsequent prompts. This bounded memory cannot compare two recordings directly.

**Response handling.** Parse server-sent events across arbitrary byte boundaries. Timestamp the first nonempty output text delta, append visible text and reconcile once at completion. Read usage from the terminal response. Never display hidden reasoning. Handle incomplete, failed, malformed and interrupted streams explicitly. Distinguish no text from [QUIET].

**Failures.** Use cancellable requests with a 10 s connection timeout and 45 s overall deadline. For invalid credentials, unsupported requests, inaccessible models or exhausted quota, disarm with a useful redacted message. For temporary rate limits honour Retry-After, otherwise cool down 30 s. For timeouts, transient network errors and 5xx, record failure and resume on a future deadline. Never automatically resend the same clip. Mock must run offline and support deterministic success, delay and failure injection.

## 5. Debug evidence and cost

Show capture status separately from request status. Include input peak, sample rate, channels, history fill, FIFO utilisation, dropped frames, busy skips, pending request, session time and mode. For each turn expose:

- Session/turn ID, clip bounds, payload size, encoding duration, dispatch time, HTTP result and model ID.
- Dispatch to first visible text, dispatch to completion and clip end to first visible text. Use a monotonic clock and anchor the clip end to capture time, not when the worker wakes up.
- Final text or quiet marker, total input, cached input, output and reasoning token counts where available. Show unavailable values as unknown. Record partial billing coverage for cancelled or failed calls.
- Per-turn and session **estimated USD**, with a documented, replaceable rate table. Keep mock usage separate. Never log keys, headers, raw audio, base64 or full request bodies.

At standard short-context rates checked 12 December 2026, uncached input is $8 and output $40 per million tokens. If usage reports billable totals without cache activity, estimate (8 × input + 40 × output) / 1,000,000. Reasoning is included in output. Apply the current cached and cache-write rates to their respective subsets only when identifiable. Flag unsupported accounting as partial. Never add audio again to a total that already includes it.

Independent audio-only sanity check at 20 billed tokens per second: a 15 s clip costs $0.0024. At a steady six calls per minute this is $0.864/hour before text and output. Use the actual sent duration for session totals. No key or paid calls are required for automated tests.

## 6. Implementation sequence and references

1. Build transparent pass-through and verify the bundle. Test capture and exact window boundaries offline.
2. Add controls and diagnostics with a simulated transport. Exercise failure and shutdown before enabling Live.
3. Implement the real adapter and run the [acceptance checks](03-acceptance.md). Leave paid verification pending if unavailable or unauthorised.

Primary references for implementation:

- [OpenAI audio understanding and inline WAV input](https://developers.openai.com/api/docs/guides/audio-understanding)
- [Astra model capabilities](https://developers.openai.com/api/docs/models/gpt-6.3-astra) and [API pricing](https://developers.openai.com/api/docs/pricing/)
- [Responses streaming events](https://developers.openai.com/api/docs/guides/streaming-responses)
- [Steinberg VST3 processing context](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html) and [JUCE AudioProcessor](https://docs.juce.com/master/classjuce_1_1AudioProcessor.html)
