# Test saves

## everything-city.sav

A working city with at least one of every building the player can build, for testing.

- **Map**: a custom 100×100 map with sea, a river with two bridges, rocks, forest, meadow, a lake and a native village (mission post included).
- **Buildings**: houses from tents up to medium insulae, and every farm, raw-material and workshop type. Also warehouses, granaries, markets, a dock, wharves and a shipyard. Every temple, small and large, for all five gods, plus the oracle. Schools, libraries, an academy, bathhouses, barbers, doctors and a hospital. Theaters, an amphitheater, a colosseum and a hippodrome, with their training buildings. Every governor's residence, the senate and forums. Gardens, plazas and every size of statue. Reservoirs, aqueducts, fountains and wells. Prefectures and engineers. Walls, towers, a gatehouse and the triumphal arch. Barracks, a military academy and three forts with their legions.
- **State at save time** (94 BC): population about 7,200, treasury about 31,500, sentiment near 100, gods content, no fires burning.
- **Economy**: an export district west of the walls sells pottery, oil and weapons to four trade partners. Wine and iron are imported. The city makes money every year, though about a fifth of its workers have no job.
- **No cheats in the save**: the trainer's no-fire/collapse toggle is only a session setting. It was on while the city filled up and off for the last simulated year before saving. After loading, the city runs on its own: a headless run of two more years raised the population to about 7,500 and the treasury to about 40,800.

It loads like any other Julius saved game: copy it to the folder where your saves go and load it from the game. The game data files (c32.emp and the rest) still have to be installed, as for any save.

### Regenerating

The save comes from the `citygen` tool in `test/citygen/citygen.c`, which builds the city headlessly with the game's own construction and simulation code:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release . && make -C build citygen
cd build/test && ./citygen everything-city.sav          # 6 simulated years by default
./citygen --check everything-city.sav 24                 # load it and let it run for 24 months
```
