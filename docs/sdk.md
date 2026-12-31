# Staff for other mods

## Trucks, without code
Put a file named `<your mod>.trucks.toml` in your mod's folder. `mod/staff.trucks.toml` explains every key. A truck of a mod needs the names of its
controls, as they stand in the item's file:

```toml
[[truck]]
item = "my_lowboy"
title = "Lowboy"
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

A truck that brings `loose` also needs `holds`, `tip` and, if it has one, `tailgate`. Trucks drive forward and back up as one piece: a trailer
that swings behind the truck is not steered yet.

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
