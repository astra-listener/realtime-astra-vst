# Rebuilding the Windows release

1. From the release tag, follow the [x64 MSVC build and test steps](../../README.md#build-and-test) in a fresh directory. Use the pinned JUCE source. For the downloadable JUCE archive, extract it and pass `-DFETCHCONTENT_SOURCE_DIR_JUCE=C:\path\to\JUCE-8.0.8` at configure time. CMake selects the static MSVC runtime.
2. From the repository root in Windows PowerShell run `.\tools\release\BuildLauncher.ps1 -OutputDirectory build\launcher`. This compiles the optional launcher for the standard Cubase 12 path and runs the dummy-key self-test. It does not install anything.
3. Package with Python 3.10+ and NSIS 3.10 on Linux or WSL with `makensis` on PATH. The Windows build folder and launcher executable must be accessible from that shell. Use the [pinned JUCE archive](https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/8.0.8) and the GNU GPLv3 text. For example, on Ubuntu run the following from the checkout.

```sh
python3 tools/release/package.py build build/launcher/AstraLauncher.exe JUCE-8.0.8.tar.gz /usr/share/common-licenses/GPL-3 build/test-setup --sandbox
python3 tools/release/package.py build build/launcher/AstraLauncher.exe JUCE-8.0.8.tar.gz /usr/share/common-licenses/GPL-3 build/release
```

4. On Windows copy only `TestSetup.exe` from the sandbox build to a fresh local test folder. Run `.\tools\release\TestSetup.ps1 -SandboxDirectory C:\path\to\test -Build C:\path\to\build`. This variant redirects files and shortcuts into that folder, uses a temporary HKCU registry entry and enables the launcher without requiring Cubase. It checks install, reinstall, shortcuts, the installed plug-in and removal. Run the production installer separately on a clean Windows test machine to check elevation, Cubase detection, component choices, Apps registration, real host discovery and uninstall.
5. Extract Setup with 7-Zip and compare the six application files with the ZIP. Publish only the production Setup, ZIP, JUCE source archive and SHA256SUMS.txt with the matching project source tag. Never distribute the sandbox setup, developer build directory, stored key or shortcut files. Verify the downloads after publishing.

For a new version, update the version in CMake, the companion source link and bundle, release documentation, dependencies and checksums together.
