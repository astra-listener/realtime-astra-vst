# Continuous listening experiment · 14 December 2026

This standalone Windows probe tests GPT-6.3 Astra over the Responses WebSocket. It generates its own tones and MIDI descriptions. It never opens a microphone, project, recording or VST. It runs independently of the plug-in.

## Run from the repository root

Windows PowerShell 5.1 and the 64-bit .NET Framework C# compiler are sufficient. The default run compiles into a temporary directory and runs offline. It needs no key.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\tools\continuity\Probe.ps1
```

**Paid runs are separate and optional.** Append `-Live` to run five consecutive turns using the process's `OPENAI_API_KEY`. Add `-LauncherKey` to use the key already saved by the Windows launcher instead. Append `-Capacity` to a Live run to replace the five turns with a single ten-minute reconstruction. These are independent experiments. Rerunning starts a new budget. The US$0.25 estimate guard per invocation uses the standard token rates below and conservative next-turn estimates for these fixed fixtures. It cannot enforce a provider-side cap. No automatic retries. Use only on a trusted machine. Model text and usage are printed, keys and audio are not.

## Live evidence

One initial connection failed before submission. Setting TLS 1.2 explicitly in the .NET Framework probe resolved it. Both successful experiments used `store: false`, low reasoning, a 160-token output ceiling and mono 44.1 kHz 16-bit WAVs. The normal test sends a new clip on each turn with the previous completed response ID, even for quiet responses. Requests run consecutively as fast as replies arrive, without wall-clock piano pauses.

| Audio seconds | Input | Cached | Writes | Output | First text | Complete | Cumulative estimated USD |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0–10 | 258 | 0 | 0 | 8 | 1.889 s | 1.934 s | 0.002384 |
| 10–15 | 617 | 0 | 0 | 8 | 1.222 s | 1.254 s | 0.007640 |
| 15–20 | 976 | 0 | 0 | 8 | 1.153 s | 1.195 s | 0.015768 |
| 20–25 | 1,362 | 0 | 1,326 | 29 | 1.047 s | 1.798 s | 0.030476 |
| 25–30 | 1,545 | 1,326 | 183 | 40 | 1.954 s | 2.700 s | 0.034724 |

Timings start immediately before sending the serialized frame. They exclude connection setup, serialization, collecting the excerpt and UI. The fifth turn reused 85.8% of billed input. This is one cache hit, insufficient to predict sustained reuse.

The opening plays MIDI pitches 88, 84, 81, 76, 72, 69 and 64 twice, rendered as detached tones. No pitch labels or MIDI description are sent for that clip. The three following clips use lower dyads with generated MIDI text. The first three responses were exactly `[QUIET]`. When asked on turn four, Astra replied:

> A descending high-to-mid-register melody of seven short, detached staccato notes, played twice with a pause between figures.

Turn five played the opening once, five semitones higher, again without pitch labels. The model could see the fourth answer.

> Yes, the opening figure returns transposed upward. The seven-note descending contour, evenly spaced rhythm, and short, detached articulation remain unchanged, but the figure sounds only once here.

### Capacity and recovery

On a fresh socket, the probe submitted a single reconstructed history containing the ten-second opening, 117 five-second copies of the same contrasting dyad passage, then the five-second transposed return. The earlier assistant replies were all scripted `[QUIET]`. The middle turns used only “Listen.” as text. This tests access to distant audio with no descriptive answer to copy. It does not measure 119 real generations, detailed MIDI overhead, an actual network failure or ten minutes of diverse piano playing.

- 600 seconds, 52,920,000 PCM bytes, 70,587,588 bytes of serialized input, 1.377 s to complete the client send, 8.853 s to first text and 9.957 s to completion.
- 15,280 input tokens, 0 cached, 15,244 writes, 68 output. Estimated US$0.155448, or **US$0.190172 total** including the five-turn test. These are usage estimates, not invoiced charges.
- Astra described two repetitions, seven notes, descending detached playing and one higher return. It called the broken-chord figure a scale and did not identify the exact interval. Both live probes asked for recall. Spontaneous recognition remains untested.

## Rollover and cost

The offline test serializes indexed placeholders for 240 five-second turns and checks ordering, quiet and visible observations, stale commits, the parent ID and replay boundaries. It also simulates losing the parent with real generated WAVs. When the limit would be exceeded the probe builds a fresh request from retained turns. Audio, MIDI text and observations before the cutoff are dropped. No longer-term summary is implemented.

| Drop at rollover | Audio after rebuilding | Rebuilds in 20 minutes | Approximate total Base64 PCM |
|---|---:|---:|---:|
| One 5 s turn | 600 s | 120 | 8,142 MiB |
| 60 s | 545 s | 10 | 740 MiB |
| 120 s | 485 s | 5 | 404 MiB |

The default probe drops one minute at a time. This keeps about nine to ten minutes. The estimates exclude headers and text. More frequent replay can be impractical even if the raw audio fits. The ten-minute experiment was one successful sample, not a guarantee of a fixed capacity across formats or service changes.

The offline cost model uses 600 standing tokens, a 10 s opening, 118 subsequent 5 s turns, 17 output tokens per turn and 20 billed audio tokens per second. Each reply reappears as context. Standard USD per million tokens are 8 ordinary, 0.40 cached, 10 for 30-minute writes and 40 output. Scenarios assume perfect reuse with new writes, ordinary input only or all input written without reuse respectively. These are illustrative, not bounds.

| New text tokens per turn | Ideal reuse | Ordinary | All writes |
|---|---:|---:|---:|
| 100 | $0.99 | $13.13 | $16.39 |
| 250 | $1.59 | $21.69 | $27.10 |
| 500 | $2.59 | $35.97 | $44.95 |
| 1,000 | $4.59 | $64.53 | $80.65 |

## Before switching the VST default

1. Measure a real ten-minute chain with realistic MIDI volume and quiet turns, against a separately approved budget. Compare a blind theme return and orchestral texture change with the existing preset. Measure cache hits, arrival latency and bills, including a cold rebuild.
2. Serialize turns and buffer new samples while waiting. Keep the audio callback unchanged. Check mono cancellation on stereo piano libraries and resampling from 48 kHz. Preserve audio and MIDI across slow responses. Never send stale audio after Stop.
3. Use a rolling local buffer with explicit replay disclosure. Test losing the connection mid-turn. Avoid retrying uncertain billed requests silently. Compare rebuilding in advance with waiting for a musical pause. Never imply the model retained unavailable audio.
4. Show accrued cost, projected next-turn exposure, cache misses and replay status. Stop before the user's estimated budget is exceeded, including during recovery. Do not silently fall back to expensive full-history uploads.

References: [Audio across turns and limits](https://developers.openai.com/api/docs/guides/audio-understanding), [WebSocket continuation](https://developers.openai.com/api/docs/guides/websocket-mode), [prompt caching](https://developers.openai.com/api/docs/guides/prompt-caching), [pricing](https://developers.openai.com/api/docs/pricing).
