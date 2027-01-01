# Build

Requirements: MSVC x64 C++17, Windows SDK, and compatible VISE SDK (`vise.h`, not bundled). Open an x64 Developer Command Prompt from the repository root:

```bat
cl /nologo /c /TC /W4 /WX /wd4324 /wd4244 /O2 /MT third_party\puff\puff.c /Fopuff.obj
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc /LD /DSTB_DIAGNOSTICS=0 /I"PATH_TO_VISE_SDK_INCLUDE" save_the_birds.cpp puff.obj bcrypt.lib comdlg32.lib user32.lib /link /Brepro /OUT:SaveTheBirdsCollisionGate.asi
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc /I"PATH_TO_VISE_SDK_INCLUDE" loader_mock.cpp /link /OUT:loader_mock.exe
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc prepare_test.cpp puff.obj bcrypt.lib comdlg32.lib user32.lib /Feprepare_test.exe
```

Run `prepare_test.exe` with your own supported `common.rpf` and a new disposable test directory. It verifies local generation, output hash, conflict preservation, unsupported-file rejection and cancellation. For loader mocks, put the built ASI in a disposable `plugins` directory with the generated test damage file in its corresponding `mods/common/data/damage` directory; then run `loader_mock.exe` with the ASI path. Additional modes: `small`, `injured`, `invalid`, `dead`, `reject`, `stale`, `fault`, `partial`. Do not distribute generated stock-derived test files.

The executable signatures, offsets and archive fingerprint are deliberately restricted to game build 1.0.2.1. Original game assets, game archives and SDK headers are not part of this repository. The included unchanged puff decoder (zlib v1.3.1, Mark Adler) is under its license in `third_party/puff/puff.h`; the two warning suppressions apply only to that third-party C source.
