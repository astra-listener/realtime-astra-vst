Astra Listener 0.8.0 for Windows x64
https://github.com/astra-listener/realtime-astra-vst

Experimental prerelease. Cubase listening tests are still pending.
Back up your project before upgrading. Version 0.8 saves new settings
that earlier versions may not read.

If you ran Setup, skip to First session.

Manual ZIP installation
Close all audio hosts and extract the ZIP. Copy the whole Astra Listener.vst3
folder into C:\Program Files\Common Files\VST3. Keep just one copy.
Keep AstraLauncher.exe outside the VST3 folder, in a trusted location.

First session
Open Cubase and add Astra Listener as an insert on your piano channel.
Select Mock, press Start and play for 12 seconds. This is a free simulation.
For a phone display, use Companion on a trusted private network only.
Keep the editor open. The local display connection uses unencrypted HTTP.

Optional Live mode
Live sends audio and optional MIDI information to OpenAI and costs money.
Each take keeps one conversation. Up to ten minutes of previous audio,
MIDI evidence and replies may be resent when history is rebuilt. Quiet
turns can also incur charges. Limit ($) defaults to US$3 per take and
uses estimates. Actual charges may exceed it. Check usage frequently.
Close Cubase before using Cubase 12 with Astra from the Start menu (or
AstraLauncher.exe from the ZIP). Requires the standard Cubase 12 location.
Cubase itself is not included. Only run trusted software and plug-ins.
The shortcut saves your key for your Windows user. Cubase, its plug-ins
and child processes can read it. Use Manage Astra API Key or run
AstraLauncher.exe --manage to change or forget it.

Removal
Forget your key first if desired. Close all hosts. Uninstall Astra Listener
from Windows Installed apps, or remove the files you copied from the ZIP.
The installer leaves saved keys, projects and old manual shortcuts alone.

Free software under GNU AGPL version 3, without warranty. See LICENSE.txt
and Notices.txt. Source and build instructions for this release are at
https://github.com/astra-listener/realtime-astra-vst/releases/tag/v0.8.0
