# Tick Buffer

Si haces clic **un poco antes** de poder saltar, el clic se guarda y se usa al tocar el suelo o un orbe.

- Ventana por modo de juego, en ticks (1/240 s)
- Perfiles, codigo para compartir, datos de tus clics y registro
- Ajusta la ventana segun tus propios clics
- Boton **Buffer** en el menu de pausa

Con el buffer activado **no se guarda progreso ni completados**.


## Practice-enhanced build (v1.1.0)

- Default buffer window increased from 6 to 10 ticks (about 41.7 ms) for Cube, Ball, UFO, Robot, Spider and Swing. Ship and Wave remain off because this buffer's core is designed around landing/orb-triggered actions.
- Removed the forced test-mode override on death and completion. Geometry Dash now controls its normal practice-record behavior instead of this mod deliberately suppressing it.
- Buffer configuration, rescued/expired counts, and per-mode timing histograms continue to persist through Geode saved values.
- The buffer does not create a persistent mid-run checkpoint after closing the game. Native Practice Mode checkpoints still behave as Geometry Dash normally implements them.


## Build workflow fix (v1.1.1 package)

The GitHub Actions workflow explicitly sets `sdk: latest` for
`geode-sdk/build-geode-mod@main`. This avoids resolving an unavailable SDK
tag from the version field in `mod.json`, which can cause the
"Unable to find tag" failure during the SDK update step.

The workflow builds Android64, Android32, and Win64, then combines the
platform artifacts. The build still needs to be run in the user's GitHub
repository; this archive is source code, not a precompiled `.geode`.


## Geode 6.2.0 compatibility target

- The mod metadata now declares Geode 6.2.0 as its minimum loader version.
- GitHub Actions is pinned to the Geode SDK 6.2.0 for reproducible builds.
- Android64 remains an explicit build target. This source archive has not yet been compiled or runtime-tested against Geode 6.2.0.
