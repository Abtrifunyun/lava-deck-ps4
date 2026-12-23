# Building Lava Deck on Windows

These steps turn the source into a package that a PS4 running GoldHEN can install. They were worked out on one
Windows 10 PC. The setup script collects the commands used there, but **it has not been run from start to
finish on a fresh PC**, so expect to fix something. Please open an issue if a step is missing.

The PS4 can't run Windows programs, so this is a **cross-compile**: the compiler runs on your PC but produces
code for the PS4.

| Piece | Job | Where |
|---|---|---|
| Lava Deck's own code | player, library, screens | `src` |
| projectM | the MilkDrop visualizer | `third_party/projectm` |
| libcross2d | text and shapes on screen | `libcross2d` |
| Shell Companion | music on the home screen | `third_party/shell-companion` |
| ps4-kit | memory, crash log, putting frames on the TV | `third_party/ps4-kit` |
| Mesa | the graphics driver, built by the setup script | `C:\PS4Dev\milkdrop` |
| mpv, FFmpeg and others | playing music | `C:\PS4Dev\pacbrew-ps4` |

The scripts expect their tools under `C:\PS4Dev`. Plan for about 20 GB of disk space.

## 1. Install the tools (once)

1. **WinLibs** (provides CMake, Ninja and pkgconf):

```powershell
winget install BrechtSanders.WinLibs.POSIX.UCRT
```

2. **Git for Windows** (provides Git Bash, which runs the setup script):

```powershell
winget install Git.Git
```

3. **.NET runtime 6 or newer** (the packaging tool needs it):

```powershell
winget install Microsoft.DotNet.Runtime.8
```

4. **Python 3.12 or newer**, from [python.org](https://www.python.org/downloads/).
5. **OpenOrbis PS4 Toolchain v0.5.4**. Get `toolchain-llvm-18.tar.gz` from the
   [OpenOrbis releases](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4) and unpack it
   into `C:\PS4Dev`, which creates `C:\PS4Dev\OpenOrbis\PS4Toolchain`.
6. **GoldHEN's toolchain**, for the player on the home screen. The PS4 refuses that part when the official toolchain
   builds it. Get `toolchain.tar.gz` from
   [illusion0001's fork](https://github.com/illusion0001/OpenOrbis-PS4-Toolchain/releases/latest) and unpack it into
   `C:\PS4Dev\oo-goldhen`, which creates `C:\PS4Dev\oo-goldhen\OpenOrbis\PS4Toolchain`.
7. **FFmpeg** and **NumPy**, for the two test sounds:

```powershell
winget install Gyan.FFmpeg.Essentials
```

```powershell
python -m pip install numpy
```

## 2. Download the PS4 libraries (once)

```powershell
python -I tools\get_ps4_libs.py
```

This downloads the PS4 libraries from [pacbrew](https://github.com/PacBrew), checks each one against a pinned
checksum, and unpacks them to `C:\PS4Dev\pacbrew-ps4`. A 404 error means pacbrew has replaced that version, and
`tools\ps4-libs.lock.json` needs updating and retesting.

## 3. Build the compiler libraries and the graphics driver (once)

In **Git Bash**, from the repo folder:

```bash
bash tools/milkdrop/setup.sh
```

It downloads clang 21, Mesa 26.0.8 and a few tools (checksums are checked), applies the PS4 patches, and builds
the C++ library and Mesa. The results go to `C:\PS4Dev\milkdrop`. You can run one step again by naming it:
`download`, `unpack`, `patch`, `libcxx` or `mesa`.

## 4. Make the test sounds and the home screen player

There is no audio in this repo. Two scripts make the demo tune and the sync beeps (once). In PowerShell, from the
repo folder:

```powershell
python art\make_demo_track.py
```

```powershell
python art\make_sync_clicks.py
```

Then the player for the home screen, in **Git Bash**:

```bash
bash tools/shell-companion/build.sh
```

It makes `build/shell-companion/sc_companion.prx`, which goes into the package. Run it again after a change in
`third_party/shell-companion`. The second one, in `test`, is for development only.

## 5. Build Lava Deck

In PowerShell, from the repo folder:

```powershell
$env:CMAKE_POLICY_VERSION_MINIMUM = "3.5"
```

```powershell
$root = (Get-Location).Path
```

```powershell
cmake --fresh -G Ninja -S "$root" -B "$root\build\ps4" "-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_TOOLCHAIN_FILE=$root\cmake\ps4-mesa.cmake"
```

```powershell
cmake --build "$root\build\ps4" --target spin_pkg
```

The result is `build\ps4\Lava-Deck-01.39.pkg`. After a code change, only the last command is needed.

## 6. Install it on the PS4

Don't update the console's system software to do this, because that can remove the jailbreak.

1. Load GoldHEN on the PS4 and turn on its FTP server in the GoldHEN settings.
2. Upload the package, replacing `<PS4-IP>` with your console's address:

```powershell
curl.exe --ftp-create-dirs -T "$root\build\ps4\Lava-Deck-01.39.pkg" "ftp://<PS4-IP>:2121/data/pkg/"
```

3. On the PS4, open **Settings > Debug Settings > Game > Package Installer** and pick the package.

## Reading the logs

Everything is in `/data/spin` on the console: `spin.log` (and `spin-previous.log` from the run before),
`crash.log`, `boot-trace.log` and `mesa.log`. Please attach them to bug reports, after checking them for anything
private: `spin.log` contains the names of your songs.

```powershell
curl.exe -o "spin.log" "ftp://<PS4-IP>:2121/data/spin/spin.log"
```

Keep `build\ps4\spin` from any build you install. `llvm-symbolizer` uses it to turn the addresses in a crash log
into function names, and it has to be from the exact build that crashed.

## Trying things on the PC

`tools/milkdrop/rehearse-mesa.sh` builds the same graphics layer for Windows (once). After that:

- `tools/milkdrop/stage.sh` builds the **stage**: the real screens running on the PC, driven by a script of button
  presses, saving screenshots. The sound player, the controller and the console's system calls are stand-ins.
- `tools/milkdrop/rehearse.sh` builds a **rehearsal** of the graphics start-up and MilkDrop.
- `tools/preset-lab` measures presets and picks good ones.

## Where the build recipe comes from

`cmake/ps4-windows.cmake` is a Windows version of pacbrew's
[ps4.cmake](https://github.com/PacBrew/ps4-openorbis/blob/master/vars/ps4.cmake). The graphics part follows
[ps4-kit](https://github.com/iHaiDeeZ/ps4-kit).
