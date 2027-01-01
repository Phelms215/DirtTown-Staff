# Staff for other mods

Three things: trucks of your own, deliveries for your mod, and since version 2 jobs for hired workers.

## Trucks, without code
Put a file named `<your mod>.trucks.toml` in your mod's folder. `mod/staff.trucks.toml` explains every key. A truck of a mod needs the names of its
controls, as they stand in the item's file:

```toml
[[truck]]
item = "my_flatbed"
title = "Flatbed"
brings = ["goods"]
tons = 40
width = 2.9
nose = 7.5
tail = 9
turns = 13
fast = 22
climbs = 14
leans = 8
load = [0, 1.1, 1]
deck = 10
gas = "throttle"
steer = "steering"
brake = "brake"
```
`load` counts its height from the ground. With `deck`, the length of a flat deck in meters, it is the middle of the deck's front edge: the deck is
drawn there with what the truck brings on it, one thing behind the other. Without it the truck has a bed of its own, and `load` is the place in it.

A truck that brings `loose` also needs `holds`, `tip` and, if it has one, `tailgate`. These trucks drive forward and back up as one piece.

### Semi trucks and lowboys
They need no entry. Staff reads the files of every installed item. A truck that pulls has `[[hitch]]` with `at`, `takes` and `couple`, and `[road_drive]`.
A lowboy has `[tow_eye]` with `like` and `eye`, and a `[deck]` or at least six `[[recovery]]` points, with a flat deck no higher than 2 m. They go together when `like` is one of what the truck `takes` and
pin and eye are about as high. The log names each one it found, or says what is missing. An entry only ranks them, or says what the file does not:

```toml
[[trailer]]
item = "my_lowboy"
rank = 5
tons = 40
deck = [2.6, 8, 0.9]      # width, length, height over the ground
deck_at = 1               # m the middle of the deck is ahead of where the item's file counts from

[[tractor]]
item = "my_semi"
rank = 5
gas = "throttle"
steer = "steering"
brake = "brake"
couple = "hitch"          # the control that takes a trailer
```
`use = false` keeps Staff from sending one.

## Dozers and excavators that workers can use
Nothing has to be listed for these. Staff reads the item's own file, the one `mod.toml` names for it or the one called like the item, and works out the rest:

- **Driving**: one `track_pair` on the first body, and a `hydrostatic_drive`. Its `left` and `right` ask two controls, or a `filter` with `throttle` and `steer`. With a
  script between, Staff takes the axis controls that move no ram, by their `ends`: `reverse` and `forward`, `left` and `right`.
- **Grading**: a `grade_hold` whose `edge` names the blade's body and its width. From there it follows the joints back to the first body: a hinge or gimbal axis
  across lifts or pitches, one along tilts, an upright one angles, each by the control its ram asks for.
- **Trenches**: a `coupler` or `bracket` with a body, and a `grade_hold` with `edge = "pinned"`. From the first body out: an upright hinge, then three hinges across, for boom,
  stick and bucket, each with a ram that asks a control. An upright hinge between the house and the boom may be there too. Anything else between them is refused.
- **Hydraulic lock**: a `press` control that says "safety", or "hydraulic lock", in its name or label.

The log says in one line what a machine can be used for, or why not.

## Deliveries, with code
Copy `sdk/staff.h`. `sdk/example` is a whole mod.

```cpp
const StaffApi* staff = StaffBind();      // from your first tick. Null: Staff is not there. Bring it yourself
const StaffOrder order = { "gravel", "Gravel", STAFF_LOOSE, 5, { x, z } };
uint32_t id = staff->Send("my_mod", &order, &Done, why, sizeof why);      // 0: why says why not
```
| | |
|---|---|
| `Send` | a truck brings it. `Done(id, delivered, left)` is called once |
| `Cancel` | the truck leaves, and `Done` says how much did not come |
| `Doing` | what it is doing, for the player to read |
| `Flag` | where the player put a flag |
| `Hired` | how many drivers the company has |

`Done` with delivered 0 means that `left` is yours again: nothing of it is on the map. Staff takes no money. Orders end with the map, and `Done` is
not called then: send what is missing again when the map is back.

## Jobs for hired workers (version 2)
Your mod says what there is to do, and does it. Staff finds the worker, shows the lines on LinkedDig and in the list on `Shift+F4`, drives the machine, pays the hours, and keeps the job in the save.
`StaffBind()` gives an older Staff too, with `version` 1: look at it before you call `Know` or anything after it.

```cpp
if (staff && staff->version >= 2) {
    StaffKind k = {};
    k.size = sizeof k; k.mod = "my_mod"; k.name = "flagger";        // both stand in saves: never change them
    k.needs = STAFF_ON_FOOT;                                        // or STAFF_WITH_MACHINE
    k.Offers = Offers; k.Start = Start; k.Step = Step; k.Stop = Stop; k.Doing = Doing; k.Keep = Keep;
    staff->Know(&k);
}
```
| you fill in | |
|---|---|
| `Offers` | the lines for what can be done now, each with a number of yours. With a machine: for that machine, or none when it is not one of yours |
| `Turn` | for lines with `turns` 1: a choice before the job, such as a width. May be null |
| `Start` | a worker takes line `choice`. Return 0 with a reason when it cannot be done. After a load it is called with what `Keep` wrote, and `choice` -1 |
| `Step` | 60 times a second. The work itself |
| `Stop` | the player stopped it, or someone else has the machine. `gone` 1: the map is closed, only forget it |
| `Doing` | what they do, in two or three words. Return 1 and they are paid, 0 while they only wait |
| `Keep` | one line of text for the save. May be null |
| `Orders`, `Told` | what the player can tell them while they work. May be null |

| you call | |
|---|---|
| `Worker` | who it is, how good, which machine, and **`taken`: the player sits in it**. Then leave its controls alone |
| `GoTo`, `Going`, `Halt` | the machine drives there, round what stands about, and stops for the player. Only one that Staff can drive: the game's own, or one from a `*.trucks.toml` |
| `Stand`, `Leave` | puts the worker there on foot, or takes them off again. Call it again to move them |
| `Hold` | a model in their right hand, how far it is turned, and whether it is held up |
| `People` | all who stand on the map, of every mod: for cars that have to stop for them |
| `Say`, `End` | a line from the worker on the screen; and the job is done |

**The figure.** Staff has the game draw its own player figure once more for each worker, with clothes of their own and their name over the head. You only say where they stand and what they hold. Where that does not work (the log says so), and beyond the nearest 12, it is a plain figure of Staff's. It is not solid: trucks that Staff drives stop for it, your own cars ask `People`, and a machine that the player drives goes through it.

**With a machine** you move its booms and legs yourself. Staff only drives, and holds the brake when it does not.

**Flaggers.** Each is one job on foot with a place, and they know each other because your mod holds all of them: one clock, and each `Step` shows its side of the paddle. `sdk/example` does just that, with "Change over now" as an order.
Cars read `People`: `kind` says that it is a flagger, `yaw` plus `turned` which way the face of the paddle looks, and `up` whether it is held up.
