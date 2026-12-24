\ SIEVE.FTH - how many prime numbers are there below 16384? A classic test of speed.   LOAD SIEVE
anew task-sieve

8190 constant size
create flags size allot

: one-sieve ( -- primes )
    flags size 1 fill
    0   size 0 do
        flags i + c@ if
            i 2* 3 +   dup i +              ( count prime k )
            begin dup size < while
                0 over flags + c!   over +
            repeat
            2drop 1+
        then
    loop
;
: sieve ( -- )
    ms@
    0 10 0 do drop one-sieve loop
    cr . ." primes, 10 times, in " elapsed cr
;

sieve
