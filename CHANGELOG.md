# Astra Listener changelog

## [0.8.0](https://github.com/astra-listener/realtime-astra-vst/releases/tag/v0.8.0) · 15 December 2026 · Windows x64 prerelease

### Continuous listening

- Each Live take now has a single conversation. Earlier playing remains available even when Astra stays quiet. Starting another take resets the conversation.
- The default opening clip lasts 12 seconds. After that the plug-in normally sends just the new playing about every five seconds. It buffers audio during slow replies and waits for the previous response before sending the next turn.
- Analysis uses 44.1 kHz mono 16-bit audio. The insert passes the original audio through unchanged.
- New inserts start in Mock with Attentive Companionship, Musical events, Use MIDI, Musical detail and Session memory enabled. The companion still works in a browser on the local network.

### Cost and privacy

- Live keeps up to ten minutes of conversation in memory. When rebuilding, it drops at least the oldest minute and resends retained audio, MIDI evidence and replies. Expect extra traffic, possible delays and additional charges.
- **Limit ($)** defaults to US$3 per take. The plug-in checks estimated spend before each request. Actual charges can exceed this estimate. Quiet replies and previously heard material can incur charges.
- Debug shows the estimated reserve, cache usage and history replays. A failed connection or missing usage stops further requests. Start a new take after investigating the cause.

### Upgrading from 0.7

Back up your project before saving it with v0.8. The plug-in keeps its VST3 ID and reads earlier settings. Window becomes First clip, Two in flight becomes Fixed interval and Recent text context is retired. Older builds may not read the new settings. Capture always starts stopped.

The Windows automated checks and an isolated installer test passed. A short synthetic Live test demonstrated recall across quiet turns. Real performances, long Live rebuilds and production installation in Cubase still need [manual verification](VERIFICATION.md).

## [0.7.0](https://github.com/astra-listener/realtime-astra-vst/releases/tag/v0.7.0) · 14 December 2026

Added the phone and tablet display, QR pairing, Windows installer, manual ZIP and optional Cubase 12 launcher.
