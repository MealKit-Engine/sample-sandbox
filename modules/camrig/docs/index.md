# Camera rigs

Two ways for a player to move the game camera. Both are view-side only: nothing here enters the simulation.

- Version 0.3.2, engine 0.9, requires the engine modules `camera`, `input`, `render`
- `view/Orbit.h`: `camrig::OrbitControl`, turning and zooming the engine's `camera::Brain` (third person spring arm, the scene's virtual cameras, cutscenes)
- `view/Side2D.h`: `camrig::Side2DCamera`, an orthographic side view on the XY plane that follows a point (`mealkit.project` `view2d`)

A game with a fixed camera, a camera placed in the scene, or its own rules needs neither: keep a few lines in your `source/view/` instead.

## In the editor

[Modules] > camrig > **Demo**, once the project's game code is built. A small scene to turn, zoom and follow in, with every setting beside it: the way to find numbers for your game before writing them down. The window ends with the code a game needs for it.

![The camrig demo](images/demo.png)

## Designer surface

System `camrig`, a view system: composition turns it on and gives its numbers, and nothing of it enters the simulation (engine docs/MODULES.md "Registered systems").

| | |
|---|---|
| Attaches to | `kind Match` |
| Numbers | `camrig::Tuning`: `sensitivity`, `zoomStep` (`view/CamrigSystem.h`; `camrig::orbitSettings` gives `OrbitSettings`) |
| Rows | none |
| Scene objects | none |
| Events | none |
| Actions | none |
| UI bindings | none |
| Rule conditions and effects | none |

View code reads them with `runner.viewSettings<camrig::Tuning>("camrig")`.

## Adding

```
tools\module.ps1 add -Project <your project> camrig
```

Input actions read from `assets/input.bindings`: `orbit` (hold to turn with the mouse), `look` (mouse movement), `turn` (gamepad stick) and `zoom` (wheel). The side camera reads only `zoom`.

## Orbit

```cpp
// source/view/Camera.h
#include "camrig/view/Orbit.h"

struct GameCamera {
    mealkit::camera::Brain brain;
    camrig::OrbitControl orbit;
};

// every frame, when no menu blocks input
cam.orbit.control(ctx.window, ctx.actions, {tuning.orbitSensitivity, tuning.zoomStep});
// menus open
cam.orbit.release(ctx.window);

// before drawing: target = the followed character's position (nullptr while there is none)
mealkit::camera::BrainInput in = cam.orbit.take(dt, target, fov);
in.shake = ctx.feedback.cameraShake();
in.ray = [&](mealkit::Vec3 from, mealkit::Vec3 to, mealkit::f32& fraction) { /* wall query for the spring arm */ return false; };
cam.brain.update(in);
cam.brain.apply(viewport, nearPlane, farPlane, frame);
```

`brain.flatForward()` is the horizontal forward direction for turning move input into world directions.

## Side view (2D)

```cpp
#include "camrig/view/Side2D.h"

camrig::Side2DCamera cam;     // cam.reset() at match start
camrig::Side2DSettings rig;   // or a field of your view tuning

cam.control(ctx.actions, rig);              // zoom
cam.update(target, dt, rig);                // follow (nullptr = stay)
cam.apply(ctx.viewport, rig, frame);        // orthographic view → frame
```

## Version history

- 0.3.2: the composed numbers in a header (`view/CamrigSystem.h`), so a game can read them
- 0.3.1: short summary, features, Korean text, cover and demo clip for the registry site
- 0.3.0: demo in the editor (`editor/`)
- 0.1.0: first version, from the engine 0.9.7 samples' orbit input and the `empty2d` template's follow camera

## Cutscenes from rules

A flow row can play a cutscene (`assets/cutscenes/<name>.cutscene`) when something happens, such as a won round, a reached checkpoint or a finished quest. Turn the system on in `assets/game.compose`:

```
kind Match
  use camrig.cutscene

order
  camrig.cutscene
  flow
```

and add a row to `assets/tables/flow.table`:

```
row ending
when matchflow.roundEnd
run camrig.cutscene.play
with ending
```

Every player sees it start on the same tick, and the game goes on behind it. A name with no file is reported when the match starts.

The game's view code shows it: keep a `camrig::CutsceneCue` (`view/CutsceneCue.h`) beside each camera brain and call `cue.update(world.state.parts, brain, cutscenes)` after each confirmed tick. The co-op sample does this.
