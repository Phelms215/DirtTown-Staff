# Staff for Dirt Town

What you order comes by truck. It drives in from the edge of the map, finds its way round trees, machines and steep ground, tips or unloads at your
flag, and drives off again. Or you fetch it yourself. With a company you hire drivers for your dump trucks.

**Not played through yet.** It was tried in the game for a short while, on one map (Flower Hill): gravel and machines were delivered, one hired driver went round between two flags, one order was picked up. Longer jobs, other maps and more than one driver have not been tried. See `TESTING.md`.

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Install [Economy](https://github.com/Phelms215/DirtTown-Economy/releases) 0.3.0 or newer.
3. Download `Staff-0.1.1.zip` from [Releases](https://github.com/Phelms215/DirtTown-Staff/releases). Put it in the game's `mods` folder as it is, or unpack it there.

It is made to go with **Economy 0.3** or newer, which hands its deliveries over. With an older Economy you can hire drivers, but orders come as they
always did. Without Economy there are test deliveries, and those of other mods.

For single player: in multiplayer it does nothing. Made for Dirt Town 0.2.0 (`8bc760ee0dcf`). On another version it stays off and says so.

## Deliveries
| Key | |
|---|---|
| `F4` | the green flag, where you stand: goods and machines are brought here |
| `F11` | at the blue flag: load up an order you fetch yourself |

The blue flag, where trucks come in, is set with a button on LinkedDig, and so is a free test delivery. All keys and settings are in the loader's settings. Neither flag is needed: goods go to where you stood when you ordered, and trucks find a place at
the edge by themselves, on a road if there is one. A loose load goes to the flag you put down for it in Economy.

| Order | Comes with |
|---|---|
| gravel, sand and the like | a dump truck, 14 m3 at a time, in as many rounds as it takes |
| goods up to 1 t | a pickup |
| heavier goods | a hooklift truck |
| several goods ordered together | one truck, up to 16 things or 14 t. What is over comes with the next |
| a machine of the game, or a long truck | on its own wheels or tracks, and it stays |
| other machines and trailers, up to 8 m | on the flat deck of a hooklift truck, where you see them |
| what is too big for that | without a truck: it is set down for you |

The game has no semi and no lowboy, so nothing comes on one yet. Goods whose model cannot be read ride as a crate.

A truck stops for you and for what is in its way, and looks for another way after a while. If it cannot get through, the order is not lost: it comes
without the truck, as it does without this mod. You pay once either way.

**Fetch it yourself.** Set "I pick orders up myself", or press the button beside an order on the hiring site. Drive to the blue flag and press `F11`.
Loose material goes into the bed of the truck you drive, as much as fits. Goods are set down beside you, to be loaded.

## Drivers
Open LinkedDig in Economy's browser. People who look for work change every day. The better they are, the faster they drive, and the more they want.
Put down the yellow flag where trucks are loaded and the red one where they tip, and give a driver the nearest free dump truck. You load it. When it is
full it goes, or you send it off, and it comes back empty.

Drivers are paid by the hour, for the hours they work. Five minutes of play are an hour. Training costs money and four hours. Someone who is not paid four
times leaves.

With **AutoDump** installed, and other mods allowed in its settings, a driver can go by one of its routes instead of the two flags.

Each company has its own crew.

## For other mods
`sdk/staff.h` brings things by truck for your mod, and a `*.trucks.toml` file adds trucks. See `docs/sdk.md`.

## Build
From WSL with the Visual Studio 2022 Build Tools: `./build.sh zip`. Tests: `test/run.sh`. MIT license. What it is built with: `THIRD_PARTY.md`.
