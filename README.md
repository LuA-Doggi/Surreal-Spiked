# Emscripten Build  

Fork of: https://github.com/dpjudas/SurrealEngine  

OpenGL Renderer partially from LupertEverett:  
https://github.com/LupertEverett/SurrealEngine/tree/openglrenderdevice  

Right now it runs engine, load code, UnrealScript runtime works, OpenGL ES 2.0 / WebGL renderer WIP, sounds, music.  

Prototype online demo of Unreal Tournament 99 demo: https://demensdeum.com/demos/SurrealEngine/ (not affilated with this fork)

# Surreal-Spiked Engine

The goal of this project is to reimplement enough of the original Unreal Engine to make the Unreal Tournament (UT99) maps playable, through linux, windows, and Webassembly.

![facingworlds](https://user-images.githubusercontent.com/5136903/125014285-afc65580-e06d-11eb-80c0-0a1992a7d0ff.jpg)

## Current status

The engine can load and render the maps. The Unrealscript VM is almost feature complete - only arrays and network conditional execution are not implemented yet.

It will attempt to load all level actors and initialize the map. However, while the menus and the HUD will appear, there are still many native functions not implemented yet. It is also quite possible some events aren't firing as they should. You will therefore see exceptions shown if you interact with them and that is where the project is at.

At the time of this writing, SurrealEngine can detect the following UE1 games:

* Unreal Tournament (v436, v451b, v469(a, b, c, d))
* Unreal (v200, v209, v220, v224v, v225f, v226f)
* Unreal Gold (v226b, v227(i, j))
* Deus Ex (v1002f, v1112fm)
* Klingon Honor Guard (219)
* NERF Arena Blast (v300)
* TNN Outdoors Pro Hunter (v200)
* Rune Classic (v1.10)
* Tactical-Ops: Assault on Terror (v3.4.0 and v3.5.0 - both running under UT436 and UT469 engines)

Clive Barker's Undying (v420) is also in the database, but there is no corresponding SHA1sum for its executable file yet.

From the list above, only Unreal Tournament v436 and Unreal Gold v226 is in a relatively playable state. Running any other game (and UT versions) can and will result in crashes.

### Unreal Tournament v436

The game launches, menu options will work and botmatches can be played, however the bots will barely have any AI (they move around sometimes and retaliate upon being attacked), and some maps will have some functionality missing (like DM-Morpheus will not have the "X leading the match" screens work).

### Unreal Gold v226

The game launches, menu options will work most of the time. Single player maps can be played, as well as botmatches. The AI will behave more or less the same as how they behave in UT. Objects from Return to Na Pali have their models appear broken.

### Deus Ex v1112fm

Only the intro flyby works. No keyboard or mouse inputs will be detected, as Deus Ex handles them differently than Unreal/UT. 

## Command line parameters

`SurrealEngine [--url=<mapname>] [--engineversion=X] [Path to game folder]`

You can simply copy paste the SurrealEngine executable inside the System folder of your UE1 game of choice, and run it from there. If no game folder is specified, and the executable isn't in a System folder, the engine will search the registry (Windows only) for the registry keys Epic originally set. If no URL is specified it will use the default URL in the ini file (per default the intro map). The --engineversion argument overrides the internal version detected by the engine and should only be used for debugging purposes.

## Windows build instructions

Use CMake to build the project. A recent version of Visual Studio, and MSVC compiler that supports C++17 is required.

On Windows, SDL2 is an optional dependency that you need to supply locally yourself (download the Visual C++ version of SDL2, extract it somewhere and point to that folder in CMake settings). Supplying SDL2 will allow you to use it as an alternative windowing system.

Other than that there are no other external third party dependencies.

## Linux build instructions

Use CMake to build the project.

From the folder you want to clone the repo to (commands should be entered in the given order):

    git clone https://github.com/dpjudas/SurrealEngine.git
    cd SurrealEngine
    mkdir build
    cd build
    cmake -DCMAKE_BUILD_TYPE=Release ..
    make -j 16

When compilation is successfully finished, `build` folder should contain these 3 executables: `SurrealEngine`, `SurrealEditor` and `SurrealDebugger`

You'll need the dev packages for the following things:

* cmake
* g++
* pthreads
* dl
* alsa (libasound2)
* SDL2

On Linux, SDL2 is required, as SurrealEngine will utilise it for its windowing functionalities and native Wayland support (with `SDL_VIDEODRIVER=wayland`).

Note that these packages won't always have the exact names given above, as it can change from distro to distro. In general, if you get an include error that looks like it is trying to include something external, then you are probably missing the dev package for that library. :)

## WebAssembly build instructions, and extras

Install and activate the Emscripten SDK, then configure and build from the repository root:

```sh
source /path/to/emsdk/emsdk_env.sh
emcmake cmake -S . -B emscripten-build -DCMAKE_BUILD_TYPE=Release
cmake --build emscripten-build --target SurrealEngine -j4
```

The engine can be compiled without game data. To bundle a legally obtained Unreal Tournament installation, configure with its `UnrealTournament` directory:

```sh
emcmake cmake -S . -B emscripten-build \
  -DCMAKE_BUILD_TYPE=Release \
  -DSURREAL_GAME_DATA_DIR=/path/to/UnrealTournament
```

Game data is preloaded into the virtual filesystem at `/UnrealTournament`; it is not copied into the source tree. For a testbench build, stage one map and the package dependencies for that map, UT's menu, and settings/key bindings to avoid bundling the entire installation:

```sh
python3 testbench/package_test_data.py
emcmake cmake -S . -B emscripten-build \
  -DCMAKE_BUILD_TYPE=Release \
  -DSURREAL_GAME_DATA_DIR="$PWD/testbench/UnrealTournament-test"
cmake --build emscripten-build --target SurrealEngine -j4
```

By default the staging script selects `DM-Tempest`. Serve the resulting Emscripten files over HTTP with cross-origin isolation headers enabled.

The WebGL 2 renderer is still experimental: it supports P8 palette textures and RGBA32F lightmaps, but does not support geometry shaders or other texture formats. A successful build is not yet a playable-game guarantee.

### Browser testbench

The `testbench/` folder contains a diagnostic page and a COOP/COEP development server. To refresh its engine bundle after building:

```sh
cp emscripten-build/SurrealEngine.{js,wasm,data} testbench/
python3 testbench/serve.py
```

Open `http://localhost:8000/`. The page logs loader milestones and resource requests; even the staged game-data bundle is large, so allow time for the initial download and virtual-filesystem setup.

If all goes well you should be left with the engine .js and .wasm, aswell as a .data file of your compressed game files. See Index.html on how to load the engine if you'd like to host yourself.

this repository already contains only enough data to build the testbench, located at 'SurrealEngine-Emscripten/testbench-wasm/UnrealTournament-test' if you want the full game (or any other game such as unreal-gold) point the build to your install, rather than the /UnrealTournament-test folder.

## Compiled Game, UI, logic, and rendering all working. Sound is iffy, and bots dont work correctly, though that is a surreal engine quirk with UT 1999.

![alt text](<Screenshot 2026-12-01 6.39.09 PM.png>)

SIDE NOTE: Unreal editor may work, but it hasnt been tested, and isnt practical in a browser enviroment yet.
