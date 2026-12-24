\ LIFE.FTH - Conway's Game of Life.   LOAD LIFE   The back key stops it, any other key makes a new world.
anew task-life

78 constant wide
23 constant high
wide 2 + constant row                    \ an empty border all round, so that the edges need no special care
row high 2 + * constant world
create old-world world allot
create new-world world allot

: cell ( x y -- offset )   1+ row * + 1+ ;
: random-world ( -- )
    old-world world erase
    high 0 do wide 0 do
        4 choose 0= 1 and  old-world i j cell + c!
    loop loop
;
: neighbours ( addr -- n )
    >r
    r@ row - 1- c@   r@ row - c@ +   r@ row - 1+ c@ +
    r@ 1- c@ +                       r@ 1+ c@ +
    r@ row + 1- c@ + r@ row + c@ +   r> row + 1+ c@ +
;
: lives? ( addr -- 0 | 1 )
    dup neighbours dup 3 = if 2drop 1 exit then
    2 = if c@ else drop 0 then
;
: next-world ( -- )
    high 0 do wide 0 do
        old-world i j cell + lives?   new-world i j cell + c!
    loop loop
    new-world old-world world cmove
;
create text-line wide allot
: show-world ( -- )
    high 0 do
        wide 0 do
            old-world i j cell + c@ if [char] O else bl then  text-line i + c!
        loop
        1 i at-xy  text-line wide type
    loop
;
: life ( -- )
    new-world world erase
    begin
        page random-world
        begin show-world next-world ?terminal until
        key drop
    again
;

cr .( Type LIFE to start.) cr
