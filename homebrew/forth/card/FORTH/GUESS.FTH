\ GUESS.FTH - find the number.   LOAD GUESS
anew task-guess

variable secret
variable tries
create answer 16 allot

: get-number ( -- n , 0 when it was not a number )
    answer 15 accept answer swap   ( addr len )
    0 0 2swap >number 2drop drop
;
: guess ( -- )
    cr ." I have a number from 1 to 100." cr
    100 choose 1+ secret !
    0 tries !
    begin
        ." Your guess? " get-number cr
        1 tries +!
        dup secret @ <> while
        secret @ < if ." Too low." else ." Too high." then cr
    repeat
    drop
    ." Right, after " tries @ . ." guesses." cr
;

cr .( Type GUESS to play.) cr
