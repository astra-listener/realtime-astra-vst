# Developing the companion

For pairing instructions see [Phone and tablet display](../README.md#phone-and-tablet-display). The VST3 embeds the three files under `dist`. Building the plug-in from a checkout does not require Node.

For changes to the browser app, use Node 22 and npm from this directory.

```sh
npm ci
npm run build
```

Rebuild the plug-in and Offline from the repository root with CMake. Commit the generated files alongside any source changes. React, React DOM and Scheduler licence notices are included in the bundle. The native QR encoder is [Nayuki v1.8.0](../src/qr/qrcodegen.hpp).

## Browser test

Run `npm test` from this directory after rebuilding Offline. It defaults to `../build-linux/Offline`. Set `OFFLINE` to override that path, e.g. `../build/Release/Offline.exe` for Windows. Set `CHROMIUM` to an installed Chromium or Chrome executable if Playwright's browser is unavailable. Optionally set `SCREENSHOTS` to an existing directory.

The test starts an Offline fixture bound to loopback. It decodes the native QR, checks access to the feed and opens two touch-enabled Chromium pages. A scripted take exercises updates and reconnects without a key or an API request.

## Data flow

The JUCE editor publishes a bounded snapshot to a worker in [Companion.cpp](../src/Companion.cpp). The worker serves the bundled app and sends changed snapshots over Server-Sent Events. Each connection gets the current snapshot on joining. A heartbeat lets the browser detect a stalled connection. Only the latest snapshot is retained for delivery after an outstanding write.

The plug-in creates a fresh random 128-bit token for each sharing session. The link carries it in the fragment. The app reads that fragment and requests `/events/<token>` on the same origin. The page shell is public to devices that can reach the listener. The stream requires the token. HTTP is unencrypted, so keep the link, QR code and network traffic private. There are no remote commands.
