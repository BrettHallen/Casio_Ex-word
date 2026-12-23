/* Shared screen colours (RGB565) for all the homebrew: dark text on white, because the EX-word's screen is so
 * reflective that a black background is hard to film. Change them here, then copy this file to ../hbl, ../explr, ../exzim. */
#define C_BG    0xffff         /* white background */
#define C_FG    0x0000         /* normal text */
#define C_DIM   0x632c         /* secondary text: dark grey */
#define C_TITLE 0x0410         /* titles: teal */
#define C_HI    0x0017         /* highlights, selected item, folders: blue */
#define C_OK    0x0400         /* success: green */
#define C_ERR   0xc000         /* errors: red */
#define C_SEL   0xb6ff         /* selected row / status bar background: pale blue */
#define C_PANEL 0xd69a         /* bars and picture margins: light grey */
