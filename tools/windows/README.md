# Cubase with Astra for Windows

This optional launcher remembers an OpenAI API key for the current Windows user. The VST3 still starts in Stopped / Mock. You choose when to start Live. The launcher does not install the VST3 or send requests to OpenAI.

## Install

From the repository root, run the following in Windows PowerShell as your usual user. Setup builds the launcher locally using the 64-bit .NET Framework 4.x C# compiler and tests it with dummy data. There is no need to enter an API key during installation.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\tools\windows\Launcher.ps1
```

Setup defaults to the standard Cubase 12 location. For another version or path, append `-CubasePath "D:\Steinberg\Cubase 14\Cubase14.exe"` with the actual path to your trusted Cubase installation. Reinstall to change the target. Existing saved keys are preserved. The execution policy option applies to this PowerShell process.

1. Close Cubase. Open **Cubase 12 with Astra** on the desktop or Start menu. The shortcut name follows the installed version you selected.
2. Paste your key into the masked field and choose **Save and launch**. Cancel leaves the key unchanged. The launcher checks the format only for empty input and spaces. The API checks validity when you use Live.
3. Use this shortcut on subsequent launches. If Cubase is already running, close it first so it can inherit the key.
4. Use **Manage Astra API Key** in the Start menu to replace or forget the key. Exit Cubase to clear its running copy. Forgetting removes the local file. To revoke a key, use the [API keys page](https://platform.openai.com/api-keys).

## Where the key goes

The launcher stores `openai.dpapi` next to `AstraLauncher.exe` in `%LOCALAPPDATA%\AstraListener`. It uses [Windows data protection for the current user](https://learn.microsoft.com/en-us/dotnet/api/system.security.cryptography.dataprotectionscope). Other applications running as that user can also decrypt it. Keep the file private.

The launcher supplies `OPENAI_API_KEY` in the new Cubase process environment. It never sets a persistent Windows environment variable or passes the key on the command line. Cubase, loaded plug-ins and child processes can access the key. Only use trusted software. For a session without a saved key, see the [manual PowerShell option](../../README.md#start-a-live-session).

## Test or uninstall

Run the test without Cubase or an API key. It uses temporary folders and a child process to test encrypted storage, replacement, environment inheritance, installation, upgrades and cleanup.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\tools\windows\Launcher.ps1 -Action Test
```

To remove the saved key as well, use **Manage Astra API Key → Forget key** before uninstalling. Uninstall removes the launcher executable and its shortcuts. It leaves the plug-in, saved key and unrelated files in place.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\tools\windows\Launcher.ps1 -Action Uninstall
```
