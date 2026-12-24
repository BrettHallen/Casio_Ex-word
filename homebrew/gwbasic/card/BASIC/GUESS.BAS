10 REM GUESS - a small game to try GW-BASIC on the EX-word
20 RANDOMIZE VAL(RIGHT$(TIME$,2))*60+VAL(MID$(TIME$,4,2))
30 CLS:N=INT(RND*100)+1:T=0
40 PRINT "I have a number from 1 to 100."
50 INPUT "Your guess";G:T=T+1
60 IF G<N THEN PRINT "Too low.":GOTO 50
70 IF G>N THEN PRINT "Too high.":GOTO 50
80 COLOR 2:PRINT "Yes! You needed";T;"guesses.":COLOR 7
90 INPUT "Again (Y/N)";A$
100 IF A$="Y" OR A$="y" THEN 30
