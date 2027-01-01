# Staff for Dirt Town

What you order comes by truck. It drives in from the edge of the map, finds its way round trees, machines and steep ground, tips or unloads at your
flag, and drives off again. Or you fetch it yourself. With a company you hire workers: they haul with your dump trucks, take a machine where you want it, or follow you with it.

**Not played through yet.** In the game, gravel and machines were delivered, one hired driver went round between two flags, one order was picked up, and one worker directed traffic. Longer jobs and several workers at once have not been tried. See `TESTING.md`. Errands, grading, trenches and the line truck jobs were only tried outside the game.

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Install [Economy](https://github.com/Phelms215/DirtTown-Economy/releases) 0.3.0 or newer.
3. Download `Staff-0.3.0.zip` from [Releases](https://github.com/Phelms215/DirtTown-Staff/releases). Put it in the game's `mods` folder as it is, or unpack it there.

It is made to go with **Economy 0.3** or newer, which hands its deliveries over. With an older Economy you can hire drivers, but orders come as they
always did. Without Economy there are test deliveries, and those of other mods.

For single player: in multiplayer it does nothing. Made for Dirt Town 0.2.0 (`8bc760ee0dcf`) and its staging5 version (`d92831bb5c11`). On another version it stays off and says so.

## Deliveries
| Key | |
|---|---|
| `F4` | the green flag, where you stand: goods and machines are brought here |
| `Ctrl+F4` | the blue flag, where you stand: trucks come in here |
| `Shift+F4` | what a worker can do with the nearest machine. Tap for the next line, hold to take it |
| `F11` | at the blue flag: load up an order you fetch yourself |
| `Shift+F11` | the names over the workers, on and off |

Both flags have a button on LinkedDig too, and so has a free test delivery. All keys and settings are in the loader's settings. Neither flag is needed: goods go to where you stood when you ordered, and trucks find a place at
the edge by themselves, on a road if there is one. A loose load goes to the flag you put down for it in Economy.

| Order | Comes with |
|---|---|
| gravel, sand and the like | a dump truck, 14 m3 at a time, in as many rounds as it takes |
| goods up to 1 t | a pickup |
| heavier goods | a hooklift truck |
| several things ordered together | one truck, however much it is. You see what finds room on the deck |
| a machine of the game, or a long truck | on its own wheels or tracks, and it stays |
| other machines and trailers | on the flat deck of a hooklift truck, where you see them |
| a big machine, with mods that have a semi truck and a lowboy | on the lowboy: below |

**On a lowboy.** The game has no semi and no lowboy, but other mods do. With both installed, a machine that is longer than 5.5 m, heavier than 8 t or too
big for the hooklift comes on them. Staff looks in the files of those mods for which truck pulls which trailer and how large the deck is. The truck comes in
at the blue flag, pulls up alongside the green one, and the machine stands beside it. Then the truck drives off. It never backs up, so give it a way through or
room to turn: about 32 m across with a short trailer, 48 m with one that is 15 m from the pin to its wheels. The truck, the trailer and the machine need three of the 20 vehicles the game allows. When there is no room for that, no way in, or nothing
the machine fits on, Staff says so once and it comes as it would without a lowboy. "big machines come on a lowboy" turns it off. This has not been seen in the game yet.

Goods whose model cannot be read ride as a crate.

A truck stops for you and for what is in its way, and looks for another way after a while. If it cannot get through, the order is not lost: it comes
without the truck, as it does without this mod. You pay once either way.

**Fetch it yourself.** Set "I pick orders up myself", or press the button beside an order on the hiring site. Drive to the blue flag and press `F11`.
Loose material goes into the bed of the truck you drive, as much as fits. Goods are set down beside you, to be loaded.

## Workers
Open LinkedDig in Economy's browser. People who look for work change every day. The better they are, the faster they drive, and the more they want.
Put down the yellow flag where trucks are loaded and the red one where they tip, and give a driver the nearest free dump truck. You load it. When it is
full it goes, or you send it off, and it comes back empty.

**Other work.** "Give them work" on the hiring site, or `Shift+F4`, for any machine of yours that can be driven by itself:

| | |
|---|---|
| Follow me | stays about 10 m behind you, on foot or in a machine, and further back when you go faster. It stops when you stop |
| Come to where I stand | drives there and parks |
| Deliver what is on it to the green flag | a loose load in a dump truck is tipped there. Anything else stays on the truck, for you to unload |
| Go to the green, yellow or red flag | drives there and parks |
| Grade what the sticks mark | with a dozer: cuts and fills until the ground is where your grade sticks want it |
| Dig a trench along the sticks | with an excavator: see below |

They drive around trees and machines and stop for you. Get in and you have the machine: an errand goes on when you get out, following ends. Without a way
they say so. With a trailer hitched they take wide turns and never back up. Where a way would
need that, they say so and stay where they are. They do not tip with a trailer behind the truck. Drivers who haul between the two flags do not look for a trailer: unhitch it first.

**Grading.** Set the game's grade sticks for a road or a pad, then give a worker the dozer. With several groups of sticks, the line above it says which one,
"Road, 7 sticks, 34 m from here". Press it for the next. For a road there is also its
width. The blade is held to the sticks by the game itself, as it is for you, and the dirt is really pushed.

- A road is graded as wide as the game draws it, 6 m, or 4, 8, 10 or 12 m: press "Width" for the next. The line between the sticks is its middle. What is wider than drawn is level across, like the rest. It ends at the last stick. In a bend it goes straight from stick to stick, so set them closer there.
- A pad of three sticks or more is all the ground between the outermost ones. One stick is 3 m to each side of it. Two are a strip.
- It is on grade when nearly all of it is within 8 cm of the mark. What is too much is spread beside it. When dirt is missing, the worker says how much. Tip some on it and send them again.
- You can move the sticks while they work. Trees and rocks on the marked ground stay, and it works around them.
- Get in and the blade is yours again. When you get out they look at the ground anew and go on.

The game's own dozer can do it, and dozers of other mods that go on tracks and have a grade hold of their own. See "Machines of other mods". Graders cannot.

**Digging a trench.** Mark it with the game's own grade sticks, set to road, at least two. The line between them is the middle of the trench. Then give a
worker one of your excavators, with a bucket on it, and choose:

| | |
|---|---|
| Sticks | which line, when you marked several. The nearest is offered first |
| Width | one bucket, 1 m, 1.5 m or 2 m. It is never narrower than the bucket |
| Depth | 0.5 to 3 m under the marks, when the marks are at ground height. Otherwise the marks are the bottom |
| Dirt | on the side of the line where you stand, or on the other. It stays 1 m or more off the edge |

They start at one end, dig down a layer at a time, and back up along the line, so they never cross the open trench. The end they back up to needs about
7 m of free, fairly level ground behind the last stick. They stop for you when you come near the arm, and wait until you step back. Get in and you have the
excavator: they go on when you get out. They stop and say why when it is too deep for the excavator, the bucket does not get into the ground, something lies
in the line, there is no room for the dirt, or you take the sticks away. Send them again and they go on where they left off. Where a bend leaves no room for
the dirt on your side, it goes on the other. The game's own excavator can do it, and tracked ones of other mods, each without a tiltrotator.
They see machines and things on the ground, trees and rocks. They do **not** know of pipes and cables that are buried or that another mod drew: look first.

**Machines of other mods.** Staff reads the machine's own file, from where the game has it, to find out which control drives it, lifts the blade or moves the arm.
It changes nothing in it. When it cannot find that out, the work is not offered, and `mods/modloader.log` says why in one line.

- It has to go on tracks. Graders and wheeled excavators are not offered, because the workers turn on the spot to line up.
- A dozer needs a blade with the game's grade hold, an excavator a boom, a stick and a bucket with nothing between them that turns to the side.
- A small excavator digs less deep and takes its time. One that is more than 4.5 m wide over its tracks is too big for a trench.
- Where the cab turns, a worker drives where the tracks point.
- When a machine has a hydraulic lock and nothing on it moves, the worker presses its button.

Workers are paid by the hour, for the hours they work. Five minutes of play are an hour. Training costs money and four hours. Someone who is not paid four
times leaves.

**Work from other mods.** A mod can bring jobs of its own. They stand in the same lists, with the same pay and the same Stop. With **Lines & Power** 0.3.0 workers drive its bucket, crane and auger trucks: they set the planned poles, put
insulators and transformers on, or work the crane for you while you are up in the bucket. Some jobs are done on foot: the worker then stands on the map, and trucks that workers drive stop for them.
What you can tell someone who is at it stands in the list on `Shift+F4` too, as "Tell" and their name. The line truck jobs have not been tried in the game.

**Workers on foot** look like the game's own player, each with clothes, hair and skin of their own that stay the same. In winter they wear winter clothes. Their name is over their head when you are within 12 m. `Shift+F11`, a button on
LinkedDig or the settings turn the names off, and the settings have the distance too. The nearest 12 workers within 120 m are drawn that way, the others as a plain figure.

With **AutoDump** installed, and other mods allowed in its settings, a driver can go by one of its routes instead of the two flags.
AutoDump has to run on your version of the game too. If it does not, Staff says so and the drivers keep to the flags.

Each company has its own crew.

## Your files
Your crew, their jobs and the flags are kept in `staff` in your Dirt Town profile (`%APPDATA%\Dirt Town\<number>`), one file for each save. Go back to an older save and the site is as it was then: what belongs to your last ten saves, and to one a day for a month, is in `kept` there, 200 MB at most. If the mod's items are missing for a while, a job with one of them waits until they are back.

## For other mods
`sdk/staff.h` brings things by truck for your mod and gives hired workers jobs of your own, with a machine or on foot. A `*.trucks.toml` file adds trucks. See `docs/sdk.md`.

## Build
From WSL with the Visual Studio 2022 Build Tools: `./build.sh zip`. Tests: `test/run.sh`. MIT license. What it is built with: `THIRD_PARTY.md`.
