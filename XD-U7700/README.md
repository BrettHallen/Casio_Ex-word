# XD-U7700 (DATAPLUS 8, Russian model)

Prep notes from 2026-12-29, before the unit arrived. **Nothing here has been checked on a real XD-U7700.** The keyboard comes from
Casio's own picture [1] and close-up photos of a unit for sale [2], which agree on every key.

## Do not do these yet

The brick-risk rules in [`XD-U6000/README.md`](../XD-U6000/README.md#do-not-do-these-yet) apply here too, because this is the same
DATAPLUS 8 generation. In short:

- Don't run any of our `UPDADN*.BIN` files, including the `header_variants` card.
- Don't install existing add-ins (Gnuboy EX, HELLO, NDUMP, SDLDR), and don't add an `infodp8.htm` to one to make it load.
- Don't choose anything under RESET, FORMAT, ERASE or UPDATE in the Test Menu.

## Cyrillic keyboard

It **is** ЙЦУКЕН (JCUKEN), squeezed onto a Latin keyboard. It is not phonetic (Q is Й, not Я) and not alphabetical.

Standard ЙЦУКЕН needs 33 letter keys, and the EX-word has 26. The 26 letters that fit are in their normal PC places, printed in black.
The other seven (Х Ъ Ж Э Б Ю Ё) normally sit to the right of P, L and M, where the EX-word has no letter keys. Casio printed them in blue
on other keys, and they need シフト (Shift).

`Shift` below means the blue label.

| Top row | Q | W | E | R | T | Y | U | I | O | P |
|---|---|---|---|---|---|---|---|---|---|---|
| Press | Й | Ц | У | К | Е | Н | Г | Ш | Щ | З |
| Shift | | | | | | | | | **Х** | **Ъ** |

| Middle row | A | S | D | F | G | H | J | K | L |
|---|---|---|---|---|---|---|---|---|---|
| Press | Ф | Ы | В | А | П | Р | О | Л | Д |
| Shift | | | | | | **Ж** | **Э** | `?` | `~` |

| Bottom row | Z | X | C | V | B | N | M |
|---|---|---|---|---|---|---|---|
| Press | Я | Ч | С | М | И | Т | Ь |
| Shift | | | | | **Б** | **Ю** | **Ё** |

### Where the seven moved letters went

| Letter | Standard Russian PC key | XD-U7700 |
|---|---|---|
| Х | `[` | Shift, O |
| Ъ | `]` | Shift, P |
| Ж | `;` | Shift, H |
| Э | `'` | Shift, J |
| Б | `,` | Shift, B |
| Ю | `.` | Shift, N |
| Ё | `` ` `` (top left) | Shift, M |

Х Ъ, Ж Э and Б Ю each stay in their own row and in their normal order. They have only moved left. Ё is the one that changes rows.

**Shift is probably press, let go, then press the letter**, not held. Casio's manual for the later XD-SR series says so for these same
seven letters [3], and our XD-LP4700 works that way. The XD-U7700's own manual wasn't found.

`?` and `~` are probably the search wildcards (one unknown letter, and any number of letters), as on our other units.

### Other ways to type Russian

Casio lists two more [1]:

- **On-screen keyboard** on the main panel, with all 33 letters on their own keys. Its rows are `ЙЦУКЕНГШЩЗХЪ`, `ФЫВАПРОЛДЖЭ` and
  `ЯЧСМИТЬБЮЁ`. That is standard ЙЦУКЕН except that Ё is at the end of the bottom row. **This is the familiar one to use.**
- **Handwriting** with the stylus.

### Dictionary keys

| Upper label | Lower label |
|---|---|
| 電源: power | |
| かんたんサーチ: easy search | 複数辞書検索: multi-dictionary search |
| 大辞泉: Daijisen (Japanese) | ブリタニカ: Britannica |
| 英和大: English-Japanese | 英露: English-Russian |
| 露和: Russian-Japanese | 露英: Russian-English |
| 和露: Japanese-Russian | 和英: Japanese-English |
| 露露: Russian-Russian | 露文法: Russian grammar |
| お気に入り: favourites | ライブラリー: library |
| メニュー: menu | 学習帳: study notebook |

## Russian content

From Casio's product and specification pages [1][4]. On sale from 14 February 2014.

| Title | Size |
|---|---|
| Concise Russian-Japanese, 5th ed. (コンサイス露和辞典) | about 106,000 entries |
| Concise Japanese-Russian, 3rd ed. (コンサイス和露辞典) | about 44,000 entries |
| Oxford Russian Dictionary (Russian-English and English-Russian) | about 500,000 entries |
| Ozhegov Russian-Russian (オジェゴフ露露辞典) | about 100,000 entries |
| Russian from Zero, grammar course (ゼロから始めるロシア語) | 23 lessons |
| Russian phrasebook (ひとり歩きの会話集 ロシア語) | |

## Hardware

| Item | XD-U7700 | Basis |
|---|---|---|
| Main screen | 528x320 colour, 5.0" under a 5.3" touch panel | Casio [4] |
| Small touch panel | 240x96 colour, 2.6" | Casio [4] |
| Internal memory | about 100 MB | Casio [4] |
| Card slots | Two. Slot 1 reads and writes, **slot 2 is read-only** | Casio [1] |
| USB, power | Micro USB, 2x AA | Casio [4], photos [2] |
| Processor | Very likely SH-4A, as for the XD-U6000 | Inference |
| Boot flash (NOR or NAND), PVOS, memory addresses | **Unknown** | - |
| Model code | Unknown. Expect `CY60x`, but don't rely on it | Guess |

## Shared with the XD-U6000, or specific to this unit

- **Probably shared:** processor, boot method, OS version, USB behaviour, add-in risk. Whatever we learn on one is a strong hint for the
  other, but confirm the model code and versions on both before running anything. The dictionary data and firmware build will differ.
- **Specific:** the printed Cyrillic keys, the Russian on-screen keyboard and handwriting, and the Russian content.
- **For homebrew:** the letter keys are in the usual QWERTY places, so key codes may well match other units. Run KEYMAP to check, once it is
  safe to run anything. Our programs' font has no Cyrillic, so typing Russian in them would need new glyphs and a Shift table like the one above.

## When the unit lands

Follow [`XD-U6000/README.md`](../XD-U6000/README.md#when-the-unit-lands), then for this model:

1. Photograph the keyboard straight on and check it against the tables above.
2. In the Russian-Japanese dictionary, try Shift then O for Х, both as press-and-release and held, and note which works.
3. Record the model code beside the XD-U6000's.

## Sources

1. Casio product page (keyboard picture, on-screen keyboard, Russian titles): http://arch.casio.jp/exword/products/XD-U7700/
2. Yahoo! Auctions listing l1249578891, seen 2026-12-29 (the same item as the ZenMarket link): https://auctions.yahoo.co.jp/jp/auction/l1249578891
3. Casio XD-SR series manual, entering Russian letters: https://support.casio.jp/exword/manual/XD-SR_ja/sr_series_full_ja/id00000087.html
4. Casio specification page: http://arch.casio.jp/exword/products/model/spec/Pcode=XD-U7700.html
