"""Package tested x64 binaries from an explicit allowlist. See README.md."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
import zipfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path, help="Windows MSVC CMake build directory")
parser.add_argument("launcher", type=Path, help="release AstraLauncher.exe")
parser.add_argument("juce", type=Path, help="pinned JUCE source tarball")
parser.add_argument("gpl", type=Path, help="GNU GPL version 3 text for VST3 SDK")
parser.add_argument("output", type=Path)
parser.add_argument("--sandbox", action="store_true", help="build only the isolated test installer")
args = parser.parse_args()
cmake = (root / "CMakeLists.txt").read_text()
version = re.search(r'AstraListener VERSION ([\d.]+)', cmake)[1]
prefix = f"Astra-Listener-{version}-Windows-x64"
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=True)
bundle = "Astra Listener.vst3"
plugin = args.build / "Listener_artefacts/Release/VST3" / bundle
dll = Path(bundle) / "Contents/x86_64-win" / bundle
manifest = Path(bundle) / "Contents/Resources/moduleinfo.json"
files = {dll: plugin.parent / dll, manifest: plugin.parent / manifest,
         Path("AstraLauncher.exe"): args.launcher}
if not re.search(r'"Version"\s*:\s*"' + re.escape(version) + '"', files[manifest].read_text()):
    raise ValueError("Wrong VST3 version")
for path in files.values():
    data = path.read_bytes()
    if path.suffix != ".json" and not data.startswith(b"MZ"):
        raise ValueError("Missing Windows binary")
    for term in ("\\Users\\", "/home/", ".pdb", "sk-proj-"):
        if any(term.lower().encode(enc) in data.lower() for enc in ("ascii", "utf-16-le")):
            raise ValueError(f"Check build for private data in {path.name}")
if b"vcruntime140" in files[dll].read_bytes().lower():
    raise ValueError("Use the static runtime for the release")
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

if "SHA256=" + digest(args.juce) not in cmake:
    raise ValueError("Unexpected JUCE archive")
notices = ["Astra Listener contributors. GNU AGPL version 3 only. See LICENSE.txt.",
           "JUCE (c) Raw Material Software Limited. Distributed under AGPLv3.",
           "VST3 SDK distributed under GPLv3. VST and Cubase are trademarks of Steinberg Media Technologies GmbH.",
           "This software is based in part on the work of the Independent JPEG Group.",
           "SheenBidi (c) 2014-2019 Muhammad Tayyab Akram",
           (root / "src/qr/qrcodegen.hpp").read_text().split("*/")[0] + "*/",
           (root / "companion/dist/app.js").read_text().split("*/")[0] + "*/",
           args.gpl.read_text(encoding="utf-8")]
with tarfile.open(args.juce) as archive:
    for name in ["LICENSE.md", "modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt",
                 "modules/juce_audio_processors/format_types/LV2_SDK/lv2/COPYING",
                 "modules/juce_graphics/fonts/harfbuzz/COPYING",
                 "modules/juce_graphics/unicode/sheenbidi/LICENSE",
                 "modules/juce_graphics/image_formats/pnglib/LICENSE",
                 "modules/juce_graphics/image_formats/jpglib/README",
                 "modules/juce_core/zip/zlib/README"]:
        notices.extend([name, archive.extractfile("JUCE-8.0.8/" + name).read().decode("utf-8", "replace")])

with tempfile.TemporaryDirectory() as tmp:
    stage = Path(tmp)
    for name, path in files.items():
        (stage / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, stage / name)
    shutil.copyfile(root / "LICENSE", stage / "LICENSE.txt")
    shutil.copyfile(root / "tools/release/Readme.txt", stage / "Readme.txt")
    (stage / "Notices.txt").write_text("\n\n".join(notices), encoding="utf-8")
    setup = out / ("TestSetup.exe" if args.sandbox else prefix + "-Setup.exe")
    subprocess.run(["makensis", "-V3", "-WX", "-DVERSION=" + version,
                    "-DINPUT=" + str(stage), "-DOUTPUT=" + str(setup),
                    *(["-DSANDBOX"] if args.sandbox else []),
                    str(root / "tools/release/Setup.nsi")], check=True)
    if not args.sandbox:
        portable = out / (prefix + ".zip")
        with zipfile.ZipFile(portable, "w", zipfile.ZIP_DEFLATED) as z:
            for path in sorted(stage.rglob("*")):
                if path.is_file():
                    z.write(path, path.relative_to(stage))
        with zipfile.ZipFile(portable) as z:
            if z.testzip() or len(z.namelist()) != 6:
                raise ValueError("Bad ZIP")
            for name, path in files.items():
                if z.read(name.as_posix()) != path.read_bytes():
                    raise ValueError("ZIP mismatch")
        source = out / "JUCE-8.0.8.tar.gz"
        shutil.copyfile(args.juce, source)
        (out / "SHA256SUMS.txt").write_text("".join(
            f"{digest(p)}  {p.name}\n" for p in [setup, portable, source]), encoding="ascii")
