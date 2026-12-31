# To try in the game
Tried once, on Flower Hill: 1, 2, 6 (gravel and machines, not a pipe), 8 (on foot, with the truck beside the flag) and 9. Not tried: 3, 4 as it is
written, 5 with these two machines, 7 and 10. Use a map that does not matter. Turn on "write what the trucks do into the log": `mods/modloader.log` then gets a line
for each truck every second.

0. **Keys.** `F4` puts down the green flag, `F11` loads up. The rest are buttons on LinkedDig. The game has `F8`, `F9` and `F10` for itself.
1. **It loads.** The log says `ready` and `8 trucks known`, and not `off`.
2. **A dump truck.** Stand on open, level ground about 60 m from the edge. `F4`, walk 15 m away, then "Send a test delivery" on LinkedDig. A dump truck comes in, backs up to the flag, tips
   10 m3 of gravel and leaves the map. In the log, "full steer turns" settles, and "bed" goes down to 0.
3. **It stops for you.** The same, and stand in its way. It stops in front of you, and goes on when you step aside.
4. **It gives up.** Set "test order" to `pipe` and block the way with machines. The pipe is at the flag in the end, once.
5. **A machine.** "test order" `excavator`, then `dozer`: they drive in on their tracks and stay.
6. **Economy.** Order gravel, a pipe and a machine. Each is paid once, and the truck itself is not charged and not in your fleet.
7. **Save** while a truck is on its way, and load it. That truck goes away. The rest of a loose load comes with a new one.
8. **Fetch it.** On LinkedDig: "I pick it up myself", drive a dump truck to the blue flag, `F11`.
9. **A driver.** Hire one, put down both flags, give them a truck, load it, "Loaded, off you go".
10. **AutoDump.** With a loading and a tipping station: "The same by AutoDump's route".

What is most likely to need a change: which way a wheeled machine steers (it finds out by itself within a few meters), how fast the bed empties, where the
crate sits on the pickup and the hooklift, and the sizes in `staff.trucks.toml`.
