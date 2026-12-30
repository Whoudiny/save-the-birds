# Build

Requirements: MSVC x64 C++17, Windows SDK, and the compatible VISE SDK `vise.h` header from the loader project (not bundled). Open an x64 Developer Command Prompt from the repository root:

```bat
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc /LD /DSTB_DIAGNOSTICS=0 /I"PATH_TO_VISE_SDK_INCLUDE" save_the_birds.cpp /link /OUT:SaveTheBirdsCollisionGate.asi
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc /I"PATH_TO_VISE_SDK_INCLUDE" loader_mock.cpp /link /OUT:loader_mock.exe
loader_mock.exe SaveTheBirdsCollisionGate.asi
```

Additional mock modes: `small`, `injured`, `invalid`, `dead`, `reject`, `stale`, `fault`, `partial`. These exercise the actual DLL with a synthetic host; they do not replace the game's physics tests. `STB_DIAGNOSTICS=0` is the quiet distribution build.

The executable signatures, offsets and archive fingerprint are deliberately restricted to game build 1.0.2.1. Do not disable those checks to support another build. Original game assets, game archives and SDK headers are not part of this repository.

