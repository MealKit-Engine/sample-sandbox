# Vehicles

Cars a player drives: they lean on their springs, slide when the tires lose their grip, drift with the handbrake, jump, and turn themselves back over. Numbers decide whether it is a kart, a sports car or a truck.
- Version 0.1.0, engine 0.9, needs the engine module `physics`
- State: `vehicle::Car` (the body itself is in the physics world)
- Simulation: `sim/Vehicle.h`, screen: `view/VehicleView.h`

## In the editor

[Modules] > vehicle > **Demo**, once the project's game code is built. Hold the mouse button in the yard and the car drives there, on the engine's real physics. Try the settings beside it while it drives. The window ends with the code a game needs for it.

![The vehicle demo](images/demo.png)

## Adding

```
tools\module.ps1 add -Project <your project> vehicle
```

```cpp
#include "vehicle/sim/Vehicle.h"
MEALKIT_FIELD(vehicle::Car, car, {}, "Car");           // in your Pool item
MEALKIT_FIELD(vehicle::Tuning, car, {}, "Car");        // in your Tuning (or a table row, for several kinds of car)

pawn.car = vehicle::spawn(physics, tuning.car, position, yaw);

// Every tick, for the cars in Pool order, before physics.step
vehicle::Input input;
input.throttle = move.y;                               // forward and back
input.steer = move.x;                                  // right is positive
input.handbrake = jumpHeld;
const vehicle::DriveResult r = vehicle::drive(physics, pawn.car, tuning.car, input, gravity, dt);
if (r.landedAfter > 10) ...                            // a dust cloud, a camera shake

vehicle::remove(physics, pawn.car);                    // when it goes
```

- `move` is the direction from your tick input, the same one a character walks with, so a car needs nothing new in the 8 bytes a player sends.
- `gravity` is what you gave `PhysicsWorld::setGravity`, as a positive number. With another value cars creep on slopes and stand too high or too low.
- `vehicle::restHeight` is how high the body's middle is when it stands: put spawn points that far above the ground, or a little more.
- `car.body` is an ordinary body: contacts, rays and `addLinearVelocity` (a boost, a push) work on it.

## Drawing it

```cpp
drawModel(carBody, position, rotation);                // the body's interpolated ones, as for other bodies
for (vehicle::u32 w = 0; w < vehicle::kWheels; ++w) {
    const vehicle::WheelPose p = vehicle::wheelPose(car, tuning.car, w, position, rotation);
    drawModel(carWheel, p.position, p.rotation);       // a wheel whose axle is its x axis
}
```

`speedRatio` (0 to 1) suits the pitch of an engine sound, `skid` (0 to 1) tire smoke and screeching, `kmPerHour` a speedometer.

## Setting up a car

| To get | Change |
|---|---|
| A kart | `mass` 200, `halfSize` 0.6 0.2 0.9, `wheelRadius` 0.15, `axleFront` and `axleRear` 0.6, `wheelSide` 0.5, `travel` 0.1, `springFrequency` 4, `grip` 2.5, `fastSteering` 0.3 |
| A heavy truck | `mass` 8000, `acceleration` 3, `braking` 7, `topSpeed` 20, `springFrequency` 1.4, `steeringTime` 0.5 |
| More drifting | `drive` Rear, `handbrakeGrip` 0.3, `fastSteering` higher |
| Less drifting | `drive` All, `grip` higher |
| A car that heels far over in fast turns | `rollResistance` 0.2, `wheelSide` 0.5, `fastSteering` 0.4 |
| Ice | `grip` 0.2 (change it while the car is on the ice, for all peers in the same tick) |

A tire gives at most `grip` times the weight on it, for speeding up, braking and turning together. So `acceleration` and `braking` above about 10 times `grip` only make the wheels slide, and front wheel drive pulls away more slowly, because the weight goes to the rear.

## Rules

- Wheels are rays from the body downwards, not bodies: nothing can hit them, and a car drives over an edge thinner than a wheel as if it were ground.
- A car doesn't push down on what it stands on, so it doesn't tilt a loose plank. Its body does push crates and other cars.
- Without gas the car rolls out, and below 1 m/s its brakes hold it, on slopes too.
- Gas against the way it rolls brakes first, then drives off that way.
- In the air it can't steer. Coming down is reported with how long it was up.
- A car that has been lying on its side or roof for `recoverAfter` is put upright, a little above where it lay (leave that much room under low ceilings).
- The body never sleeps. A parked car costs about as much as a driving one: four rays a tick.
- The same inputs give the same result on every peer and after a rewind (the tests compare one and three physics threads, and a run from a snapshot).

## Designer surface

| | |
|---|---|
| Attaches to | none yet: a composed system can't reach the physics world, so the game calls `drive` |
| Numbers | `vehicle::Tuning`, in your game's tuning |
| Rows | none; use `Tuning` as a table row for several kinds of car |
| Scene objects | none |
| Events | none; `drive` returns landing and turning over |
| Actions | none |
| UI bindings | none; `kmPerHour` and `speedRatio` for your view model |
| Rule conditions and effects | none |

## Reference

| Function | What it does |
|---|---|
| `spawn`, `remove` | The car and its body |
| `drive` | One tick |
| `recover` | Upright where it is, standing still |
| `restHeight`, `forward`, `up` | Queries |
| `wheelPose`, `kmPerHour`, `speedRatio`, `skid` (`VehicleView.h`) | View values |

## Version history

- 0.1.0: first version
