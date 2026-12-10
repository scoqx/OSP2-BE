# Building OSP2-BE from source

This page is for developers. Players only need the ready-made
[`zz-osp-pak8be.pk3`](https://github.com/diwoq/osp2-be/releases/latest/download/zz-osp-pak8be.pk3).

## Requirements

- [CMake](https://cmake.org/) **3.25 or newer**
- [Ninja](https://ninja-build.org/)
- A C compiler: **GCC** or **Clang**, or **MinGW** on Windows

## Compile

From the repository root, configure and build with:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The Release artifacts are placed in `build/Release/osp/`.

## What's in the build?

| File | What it is |
| --- | --- |
| `zz-osp-pak8be.pk3` | Mod asset package and QVMs |
| `vm/cgame.qvm`, `vm/ui.qvm` | Compiled client-game and UI virtual machines |
| `cgamex86_64.so` / `cgamex86_64.dll` | Native client-game module for Linux / Windows |
| `uix86_64.so` / `uix86_64.dll` | Native UI module for Linux / Windows |

## Build options

| CMake option | Default | Description |
| --- | :---: | --- |
| `BUILD_MOD_LIBRARIES` | `ON` | Build native mod libraries |
| `BUILD_MOD_QVMS` | `ON` | Build mod QVMs |
| `BUILD_MOD_PK3` | `ON` | Build the mod PK3 package |
| `BUILD_TESTS` | `OFF` | Build tests |

For example, enable tests when configuring the build:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
```
