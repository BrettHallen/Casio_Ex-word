10 REM SPEED - checks pauses, SOUND timing, speed and drawing. Takes about half a minute
20 KEY OFF:SCREEN 0:WIDTH 80:CLS
30 PRINT "GW-BASIC speed test. Takes about half a minute.":PRINT
40 PRINT "1. Pause loop, 10000 turns: ";:GOSUB 300
50 FOR I=1 TO 10000:NEXT
60 GOSUB 400:PRINT E;"seconds (should be 10)"
70 PRINT "2. SOUND timing, 182 ticks: ";:GOSUB 300
80 FOR I%=1 TO 182:SOUND 20000,1:NEXT
90 SOUND 32767,1:GOSUB 400:PRINT E;"seconds (should be 10)"
100 PRINT "3. Speed: ";:GOSUB 300:N=0
110 X=X+1:N=N+1:IF VAL(RIGHT$(TIME$,2))<>(S+5) MOD 60 THEN 110
120 PRINT INT(N*3/5);"statements per second"
130 PRINT:PRINT "Take a photo, then press any key for the drawing test."
140 PRINT "A box crosses the screen 3 times. It should move smoothly."
150 IF INKEY$="" THEN 150
160 SCREEN 1:COLOR 1,1:CLS:DIM B%(300):LINE (0,0)-(31,31),2,BF:LINE (0,0)-(31,31),3,B
170 GET (0,0)-(31,31),B%:CLS:LOCATE 2,2:PRINT "Is the box moving smoothly?"
180 FOR J=1 TO 3:FOR X=0 TO 284 STEP 4:PUT (X,80),B%,XOR
190 SOUND 20000,1:PUT (X,80),B%,XOR:NEXT X,J
200 SCREEN 0:WIDTH 80:KEY ON:END
300 A$=TIME$
310 IF TIME$=A$ THEN 310
320 GOSUB 500:B=E:RETURN
400 GOSUB 500:E=E-B:IF E<0 THEN E=E+86400!
410 RETURN
500 A$=TIME$:S=VAL(RIGHT$(A$,2)):E=VAL(LEFT$(A$,2))*3600+VAL(MID$(A$,4,2))*60+S:RETURN
