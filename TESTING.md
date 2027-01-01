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
5. **A machine.** "big machines come on a lowboy" off, "test order" `excavator`, then `dozer`: they drive in on their tracks and stay.
6. **Economy.** Order gravel, a pipe and a machine. Each is paid once, and the truck itself is not charged and not in your fleet.
7. **Save** while a truck is on its way, and load it. That truck goes away. The rest of a loose load comes with a new one.
8. **Fetch it.** On LinkedDig: "I pick it up myself", drive a dump truck to the blue flag, `F11`.
9. **A driver.** Hire one, put down both flags, give them a truck, load it, "Loaded, off you go".
10. **AutoDump.** With a loading and a tipping station: "The same by AutoDump's route".

11. **A trench.** Never tried in the game. Open, level ground, an excavator with a bucket, two grade sticks set to road, 10 m apart, marks at ground height. Stand on one side, `Shift+F4`
   beside the excavator: "Width: one bucket", "Depth: 1 m", then "Dig a trench along the sticks". It lines up, digs, and puts the dirt on your side. Then: walk up to the arm (it stops),
   get in and out again (it goes on), pull a stick (it stops and says so), save half way and load. The log has two lines on its arm, which are needed when it digs wrong.
   Look at: does the bucket go where it digs, does it empty, how long one bucket takes, do the walls stand, does it stop short of the bottom.

What is most likely to need a change: which way a wheeled machine steers (it finds out by itself within a few meters), how fast the bed empties, where the
crate sits on the pickup and the hooklift, and the sizes in `staff.trucks.toml`.
12. **Grading.** Nobody has seen this in the game. Turn on the setting for the log. On nearly level dirt: one stick, mark 10 cm up, dozer 15 m away, a worker on it: "Grade what the sticks mark".
   The blade comes up, it drives there, lowers the blade, pushes, backs up. Then a pad of four sticks 15 m apart on ground with a bump and a dip, then a road of three sticks with a bend.
   Get in halfway: the blade obeys you, no hold is left on. Get out: it goes on. Stop it. Pull the sticks while it works: "The sticks are gone". Save and load halfway.
   In the log: "blade at": edge comes to mark + wanted within a few seconds, and it says "held". Without "no grading by hired workers" at the start.
13. **A road's width.** Three road sticks 15 m apart: "Width: as drawn, 6 m" above "Grade what the sticks mark". Press it: 4, 8, 10, 12 m, and back. Grade one at 8 m, save halfway and load: it goes on at 8 m.
14. **A dozer of another mod.** Never tried in the game. Setting for the log on. Stand beside it, `Shift+F4`. The log says once "workers can drive it, grade with it". First "Go to the green flag", then one stick as in 12.
   Look at: does it drive ahead and not back, does the blade come up, go down and hold, does the log say "held". Then a pad, then a road.
15. **An excavator of another mod.** Never tried in the game. First turn its cab to the side, then "Go to the green flag": it has to drive where the tracks point. Then a trench as in 11, 1 m deep, for a small one 0.5 m.
   The log has two lines on its arm: how far its hinges are apart, and what its file says. One with a hydraulic lock: nothing moves for about 3 seconds, the log says that its button is pressed, then it works.
   Look at: does each part of the arm go the right way, does the bucket empty all of its dirt, does it stand clear of the heap. One that is far too big says "No trench with this one".

What is most likely to need a change: which way a wheeled machine steers (it finds out by itself within a few meters), how fast the bed empties, where the
crate sits on the pickup and the hooklift, and the sizes in `staff.trucks.toml`.

13. **A lowboy.** Nobody has seen any of this in the game. A semi truck and a lowboy from other mods, open level ground, the green flag 80 m from the edge, the setting for the log on.
   - Once at the start the log has a line for each truck that pulls and each lowboy, and "pairs of a truck and a lowboy go together".
   - "test order" `dozer`. Truck and trailer come in, one behind the other. The log says "took its trailer after ... s". If it says "did not take its trailer", that line and the ones before it are what is needed.
   - They drive. Does the truck steer and brake? Are the trailer's brakes off? Does the dozer stand on the deck, not over or in it, and the right way round? For the game's own machines the log has their size.
   - It pulls up beside the flag, the dozer stands at the flag, once, and the truck and the trailer are both gone in the end.
   - Call one off half way. Save with one on its way, and load: truck and trailer go away. With 18 vehicles on the map: one sentence, and it drives in by itself.
   - Economy: the machine is paid once. Truck and trailer are neither charged nor in your fleet.
   - Hitch a trailer to a truck of yours: "Follow me", then "Go to the green flag" out of a dead end. It refuses in one sentence.
14. **On foot.** Nobody has seen this in the game. It takes the SDK's example, `staff_example`, beside Staff. Hire two people. `Shift+F4`: "On foot: Hold a paddle where I stand". A figure stands there, feet on the ground, a paddle in its right hand, and the second one
   faces away from the first. Two of them take turns. "Tell <name>", "Change over now" does it at once. Have a hired driver go past: the truck stops for them. Stop one. Save and load: both stand there again.
    **The game's figure and the names.** Seen on staging5 with one hired flagger: the figure, the paddle and the name. Still to look at: several workers at once, one walking, a winter map, the button on LinkedDig, and version `8bc760ee0dcf`.
15. **Line trucks.** With Lines & Power 0.3.0: its `TESTING.md` has the list.
