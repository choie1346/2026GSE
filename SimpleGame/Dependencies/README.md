# Windows libraries

The project links `Dependencies/$(Platform)` (`Win32` or `x64`) and copies
`glew32.dll` and `freeglut.dll` next to the executable after each build.
Do not mix architectures or rely on copies installed in Windows system folders.
The legacy `.lib` files directly under `Dependencies` are not used by the project.

- GLEW 2.1.0: official Windows release, matching the existing GLEW headers.
  [Archive](https://github.com/nigels-com/glew/releases/download/glew-2.1.0/glew-2.1.0-win32.zip)
  SHA256: `80CFC88FD295426B49001A9DC521DA793F8547AC10AEBFC8BDC91DDC06C5566C`.
  Both platforms use the release import library and DLL from this archive.
- FreeGLUT 3.6.0: built from the official source release with VS 2022/v143,
  Windows SDK 10.0.26100.0, Release configuration, shared library only.
  [Archive](https://github.com/freeglut/freeglut/releases/download/v3.6.0/freeglut-3.6.0.tar.gz)
  SHA256: `9C3D4D6516FBFA0280EDC93C77698FB7303E443C1AAAF37D269E3288A6C3EA52`.
  The existing public headers use the compatible GLUT API subset needed by the game.

Licenses are included in `LICENSE.glew.txt` and `LICENSE.freeglut.txt`.
Debug and Release game configurations use the same release DLLs.

To rebuild FreeGLUT, extract the archive and run the following for each
architecture (`Win32` and `x64`), using separate build folders:

```powershell
cmake -S freeglut-3.6.0 -B freeglut-x64 -G "Visual Studio 17 2022" -A x64 -DFREEGLUT_BUILD_DEMOS=OFF -DFREEGLUT_BUILD_STATIC_LIBS=OFF
cmake --build freeglut-x64 --config Release --target freeglut
```

Copy `lib/Release/freeglut.lib` and `bin/Release/freeglut.dll` into the matching
platform directory here. Upstream source builds can emit compiler warnings;
the game solution does not rebuild those sources.

Build the game solution with `Platform=x86` or `Platform=x64`.
When building the `.vcxproj` directly, the 32-bit platform is named `Win32`.
