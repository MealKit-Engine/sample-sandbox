# Vehicles

Cars and motorbikes a player drives: they lean on their springs, slide when the tires lose their grip, drift with the handbrake, jump, and turn themselves back over. Numbers decide whether it is a kart, a sports car, a truck or a motorbike.
- Version 0.2.0, engine 0.9, needs the engine module `physics`
- State: `vehicle::Car` (the body itself is in the physics world)
- Simulation: `sim/Vehicle.h`, `sim/VehicleSystem.h` (module composition), screen: `view/VehicleView.h`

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
    if (!vehicle::hasWheel(tuning.car, w)) continue;   // a motorbike has two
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
| A motorbike | `twoWheels` true, `mass` 220, `halfSize` 0.22 0.3 0.9, `wheelRadius` 0.32, `axleFront` and `axleRear` 0.7, `travel` 0.25, `springFrequency` 2.5, `topSpeed` 38, `acceleration` 11, `grip` 1.8, `steering` 0.4, `fastSteering` 0.035, `rearGrip` 1.5, `rollResistance` 0.8 |
| More drifting | `drive` Rear, `handbrakeGrip` 0.3, `fastSteering` higher |
| Less drifting | `drive` All, `grip` higher |
| A car that doesn't spin around when it is steered hard at speed | `rearGrip` 1.3 to 1.5: it runs wide instead. Racing cars and every motorbike want this |
| A car that heels far over in fast turns | `rollResistance` 0.2, `wheelSide` 0.5, `fastSteering` 0.4 |
| Ice | `grip` 0.2 (change it while the car is on the ice, for all peers in the same tick) |

A tire gives at most `grip` times the weight on it, for speeding up, braking and turning together. So `acceleration` and `braking` above about 10 times `grip` only make the wheels slide, and front wheel drive pulls away more slowly, because the weight goes to the rear.

## Motorbikes

`twoWheels` gives one wheel in front and one behind. The rider keeps it up: it leans into a turn as far as speed and turn need, at most `lean`, and comes back upright on the straight and in the air. `balance` is how fast. `rollResistance` works lengthways here: near 1 the front wheel stays down however hard it speeds up or brakes, near 0 it rears up.

A motorbike that ends up more than 60 degrees over (hit from the side, a bad landing) has fallen. It lies there until `recoverAfter` puts it upright, like a car on its roof. What happens to the rider is your game's rule: `vehicle::up(rotation).y` below 0.5 says it is down.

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

System `vehicle`, for module composition (engine docs/MODULES.md "Composition"). A composed system can't reach the physics world, so your game still calls `drive`. The system turns what the car does into events for flow rows, and gives back an engine power that rows can change.

```
kind Car
  use vehicle
```

```
row jump_boost
when vehicle.landed
run vehicle.boost
amount 40
duration 1.5
```

| | |
|---|---|
| Attaches to | the object kind of your cars |
| Numbers | `minJump` (shorter hops don't count), `minDrift` and `driftSpeed` (what counts as a drift). How a car drives is `vehicle::Tuning`, in your game's tuning or a table |
| Rows | none; use `Tuning` as a table row for several kinds of car |
| Scene objects | none |
| Events | `landed` (its value is the seconds in the air), `drift` (it has lasted `minDrift`), `driftEnd` (its value is the seconds), `recovered` |
| Actions | `boost` (`amount` percent more engine power and top speed, below 0 for less, for `duration`; 0: until `stopBoost`), `stopBoost` |
| Outputs | `enginePower` (1: normal), `carSpeed` (m/s) |
| UI bindings | none; `kmPerHour` and `speedRatio` for your view model |
| Rule conditions and effects | none |

`landed` carries the seconds in the air and a row multiplies its amount by the event's value, so here a jump of half a second gives 20 percent.

The game's code does this once:

```cpp
const f32 power = parts.value("Car", id.slot, "enginePower", 1.0f);
const vehicle::DriveResult r = vehicle::drive(physics, car.drive, vehicle::powered(tuning, power), input, gravity, dt);
if (vehicle::Rules* rules = parts.edit<vehicle::Rules>("Car", id.slot, "vehicle")) vehicle::report(*rules, car.drive, r, tuning);
```

## Reference

| Function | What it does |
|---|---|
| `spawn`, `remove` | The car and its body |
| `drive` | One tick |
| `recover` | Upright where it is, standing still |
| `restHeight`, `wheelCount`, `forward`, `up` | Queries |
| `report`, `powered` (`VehicleSystem.h`) | Between your game and the composed system |
| `hasWheel`, `wheelPose`, `kmPerHour`, `speedRatio`, `skid` (`VehicleView.h`) | View values |

## Version history

- 0.2.0: motorbikes, the composed system `vehicle`, `rearGrip`. `skid` takes the tuning as well
- 0.1.0: first version
