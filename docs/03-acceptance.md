# First-pass acceptance checks

**VST3 listening prototype · v0.1**

Use the [prototype specification](02-prototype-spec.md) for expected behaviour and [product brief](01-product-vision.md) for the research questions. Mark each check **Pass**, **Fail** or **Not run**. Record the build, host, sample rate, block size and evidence. Separate automated results from observations in Cubase.

## A. Offline and mock checks

| ID | Exercise | Pass condition |
| --- | --- | --- |
| A1 | Follow the README in a clean Windows x64 build directory. Run the test target. | The Release VST3 bundle and tests build. Tests pass without a key or paid requests. |
| A2 | Feed known mono and stereo samples at 44.1 and 48 kHz, including irregular block sizes. Run stopped, capturing and with a slow mock. | Output matches input sample for sample. Reported latency is zero. Callback review finds no blocking work or allocation. |
| A3 | Feed 35 seconds of indexed test audio at the defaults with immediate mock replies. Decode the actual outgoing WAVs in the test transport. | Exactly three windows cover 0–15, 10–25 and 20–35 seconds. Correct rate, channels, PCM16 samples and five seconds of shared content. Nothing sent before 15 seconds. |
| A4 | Try W = N = 5, then W = 3 and N = 5. Set N to zero. | The first case gives adjacent clips, the second leaves two-second gaps and the invalid value cannot start. |
| A5 | Hold the first default request open from 15 to 28 seconds. Simulate an overflow separately. | The 25-second deadline is skipped. The next request covers 20–35 seconds. No concurrent request or backlog. A gap forces a full refill and increments diagnostics. |
| A6 | Simulate split streaming events, [QUIET], a timeout, 401, 429 and a broken response. Test context on and off. | One result per turn, correct error handling, no duplicate text or fabricated success. Prior observations are bounded and omitted when disabled. No earlier audio is resent except natural window overlap. |
| A7 | Feed mock usage of 1,000 uncached input and 200 output tokens including 80 reasoning tokens. Then omit usage. | The fixture estimate is $0.016. Missing usage is marked unknown. No double counting or contribution to live spend. |

## B. Cubase smoke test

- [ ] **B1 · Load.** Scan the bundle and insert after a piano instrument. Play without recording. Verify peak activity, audible pass-through and no automatic upload. Check Live without a key gives a clear error.
- [ ] **B2 · Listen.** Start Mock and play for two minutes at a known stable buffer size. Verify visible turn timing, no new audible glitches or host overloads relative to bypass, and a responsive editor while a reply is delayed.
- [ ] **B3 · Stop.** Stop during a request, restart, close and reopen the editor, reload the project and remove the plugin. No hang, stale reply or unexpected re-arming. Check that bypass and offline export submit no audio from those periods.

## C. Live proof

Use an authorised API account and a short original performance. This step sends audio to OpenAI and incurs usage charges. Keep the test to two requests by setting W = 6 s and N = 20 s. Disable context. Start a timer when arming.

1. **C1 · Known contrast.** Play short, separated low notes during seconds 0–6. Play connected, sustained high notes during seconds 20–26. Use a neutral prompt such as “Describe the register and articulation you hear in this clip in one sentence.” Do not reveal the intended contrast. Stop after the second result or before second 46, whichever comes first.
2. **C2 · Evidence.** Verify the live model ID, request outcome, window bounds, first-text and completion times, text and available usage. Confirm no credentials or audio payloads appear in logs. If a slow response skips a turn, record it and use a longer interval for a separately authorised repeat.

**Connection passes** when at least one real request containing captured Cubase audio completes with a visible Astra response. **Musical contrast is demonstrated** when both replies match the corresponding changes. Report these findings separately. If the model misses a change, preserve the observation. Do not adjust the prompt to supply the answer.

## Handoff

Report the bundle location, reproducible commands, automated results, Cubase results, live evidence and any remaining blockers. A mock-only run establishes offline readiness. Leave live verification open until C1–C2 have been attempted with real audio. Do not claim host validation from unit tests.

For a later exploratory session, compare the same passage twice with different voicing and record whether comments were timely, specific, repetitive or distracting. No subjective quality threshold blocks the first engineering pass.
