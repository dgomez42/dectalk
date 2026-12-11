# DECtalk add-on for NVDA

`devops/vs2022/dt_nvda.bat` (run by the Visual Studio 2022 job after `dt_copyfiles.bat`) builds
`dist/dectalk.nvda-addon`. Install it by opening the file with NVDA running.

## What is in the add-on

| File | What |
|---|---|
| `manifest.ini` | Add-on name and version. `lastTestedNVDAVersion` must be 2026.1 or later, or NVDA 2026.1 refuses to load the add-on. |
| `synthDrivers/dectalk.py` | The synthesizer driver (voices, rate, pitch, inflection, volume, SPF, shorter pauses, index marks). |
| `synthDrivers/dectalk/DECtalk.dll`, `dtalk_us.dic` | The 32-bit US English engine and its dictionary, from the IA32 build. |
| `synthDrivers/dectalk/dthost.exe` | A 32-bit helper (`src/nvda/dthost.c`) that loads the DLL. |
| `synthDrivers/dectalk/vcruntime140.dll` | The 32-bit Visual C++ runtime the DLL needs, which 64-bit NVDA does not ship. |

## Why a helper program

NVDA 2026.1 and later are 64-bit only, so they cannot load a 32-bit DLL. The 64-bit DECtalk.dll does not work for
speech to memory either: `Report_TTS_Status` and the `TextToSpeechStartupEx` callback pass the buffer address as a
32-bit `LONG`, which cuts it off on 64-bit Windows. The driver therefore starts `dthost.exe`, which loads the 32-bit
DLL, and the two talk over pipes:

- driver to `dthost.exe`: `S` speak text, `C` stop (reset the engine), `Q` quit;
- `dthost.exe` to driver: `R` sample rate, `A` audio, `I` index mark at its place in the audio, `K` stop done.

`dthost.exe` pumps the engine's window messages on its main thread and runs `TextToSpeechReset` on a second
thread, so stopping speech cannot freeze NVDA (the old driver had `TextToSpeechReset` turned off for that reason,
so speech it had already queued kept playing after a stop). The same add-on works with 32-bit NVDA.
