# Games on the EXZIM card

Ten games are in [`sdcard/GAMES`](sdcard/GAMES). All are Z-machine version 3, and each may be redistributed under the licence shown.
EXZIM can run a story with up to 14,264 bytes of dynamic memory (the part that changes during play), and it lists up to 200 stories.

| File | Game | File size | Dynamic memory | Licence | Source |
|---|---|---|---|---|---|
| `ADVENT.Z3` | Adventure (Colossal Cave, 350 points): Crowther and Woods, ZIL version by Tara McGrew | 73,500 | 12,720 | GPL 3 (see note) | [taradinoc/zilf](https://github.com/taradinoc/zilf), `sample/advent`; compiled here, one change |
| `TRISTAM.Z3` | Tristam Island: Hugo Labrande. A full-length island mystery | 125,952 | 11,366 | CC0 | [hlabrand/tristam-island](https://github.com/hlabrand/tristam-island), author's file |
| `CALYPSO.Z3` | Calypso: dave-f. Small adventure that starts in a lighthouse | 43,008 | 5,026 | GPL 3 | [dave-f/calypso](https://github.com/dave-f/calypso), author's file |
| `DARKPIT.Z3` | Dark Pit: Andy Kosela. Dungeon escape with dice-roll combat | 27,490 | 2,063 | MIT | [akosela/darkzil](https://github.com/akosela/darkzil), author's file |
| `HORROR.Z3` | The Library of Horror: Pablo Martinez and Fredrik Ramsberg. Short sample game | 35,840 | 2,800 | MIT | [johanberntsson/PunyInform](https://github.com/johanberntsson/PunyInform), compiled here |
| `TICTAC.Z3` | The Tic Tac Story: Turcic, Horvat and Horvat. Very short alien abduction | 32,256 | 2,799 | Unlicense (public domain) | [schef/if_a_tic_tac_story](https://github.com/schef/if_a_tic_tac_story), authors' file |
| `CLOAK.Z3` | Cloak of Darkness: Roger Firth. Three-room demo, good for a quick test | 26,112 | 2,407 | MIT | [johanberntsson/PunyInform](https://github.com/johanberntsson/PunyInform), compiled here |
| `ZORK1.Z3` | Zork I | 86,838 | 11,282 | MIT | [historicalsource/zork1](https://github.com/historicalsource/zork1) |
| `ZORK2.Z3` | Zork II | 92,524 | 11,767 | MIT | [historicalsource/zork2](https://github.com/historicalsource/zork2) |
| `ZORK3.Z3` | Zork III | 87,984 | 12,548 | MIT | [historicalsource/zork3](https://github.com/historicalsource/zork3) |

Licences are beside the games: `ADVENT.TXT` for `ADVENT.Z3` and so on, and `LICENSE.TXT` for Zork. Keep them together when you share the card.
The source of the two GPL games is in [`games-src`](games-src).

**Adventure's licence:** the ZILF repository is under GPL 3, but the game's own source files have no licence line. We read the repository's
licence as covering them.

## Tests (2026-12-23)

EXZIM works on an XD-N4800, but the tests below were done on a PC and in an emulator. For the seven new games:

- Each one starts, plays a short script, saves and restores in the PC build and in `EXZIM.BIN` in the SH-4 emulator. The screens were identical.
- The text matched Frotz to the end of the script for Tristam Island, Calypso, Library of Horror, Cloak and Tic Tac. Adventure and
  Dark Pit matched until the first random event.
- At least three runs of 500 random commands each on the PC build ended without an EXZIM error. The stack peaked at 185 of 640 words.
- Only Cloak of Darkness was played to a win.

Adventure and Tristam Island will be the slowest, averaging about 70 and 90 card reads per command in the random runs, with a worst case of about 600.

## The change to Adventure

As published, it leaves 1-5 unused values on the stack every turn. That stopped EXZIM with "Stack overflow" after about 180 turns.
Each turn now runs in its own routine, which clears them. The change is marked in `games-src/advent/advent.zil`.

To rebuild it, compile with ZILF commit 0d43be7: `zilf build -I <zilf>/zillib advent.zil advent.z3`.
The two PunyInform samples were built from commit 293843d with Inform 6.45 (DavidKinder/Inform6):
`inform6 +<PunyInform>/lib -v3es '$OMIT_SYMBOL_TABLE=1' cloak.inf`.

## A bug in Zork III

Commands such as `take air` and `take north` make this release write outside its own memory. Frotz stops with "Store out of dynamic memory".
EXZIM ignores the write, prints a line of nonsense and carries on.

## Left out

No game with a clear licence was too big for memory.

**Would fit or might fit, but the licence is missing or unclear**

| Game | Why |
|---|---|
| Mini-Zork I (52,216 bytes, 8,583 dynamic) | Its repository says it is "not considered to be under an open license". Microsoft's MIT release covers Zork I-III only |
| Submarine Sabotage (65,536 bytes, 7,043 dynamic) | Free to download, but "Copyright Garry Francis" with no licence. We checked this one; his many other PunyInform games may be the same |
| Madman, SchoolAdventure | MIT from the person who ported them, but nothing shows that the authors of the 1983 and 1985 originals agreed |
| The Fantasy Dimension, Mars 2049 AD, Adventure (PunyInform version) | No licence given in the IF Archive listing |
| Haunted House | MIT port of a Radio Shack game, with no sign of permission. Also version 5 |

**Clear licence, but not version 3**

Wyrmward, Vanyar, Dust, Strike Force and The Bean Stalker are MIT. They don't compile as version 3 without rewriting parts of them.
