\ ex.fth - what the EX-word adds to pForth. Compiled into the dictionary by tools/mkdic.sh.
anew task-ex.fth
decimal

: EX.FILE ( <name> -- $name , ".FTH" is added when there is no dot )
    bl word count
    dup 0= abort" Which file? Give its name after the command."
    ex.name
;
: LOAD ( <name> -- , compile a file )   ex.file count included ;
: EDIT ( <name> -- , change a file or make a new one )   ex.file ex.edit ;
: LIST ( <name> -- , show a file )
    ex.file cr dup ex.list IF ." Could not find file " count type cr abort THEN drop ;
: DELETE ( <name> -- , delete a file )
    ex.file dup count delete-file
    IF ." Could not delete " count type cr abort THEN drop ;

\ what KEY gives for the keys that are not characters
128 constant K-UP      129 constant K-DOWN
130 constant K-LEFT    131 constant K-RIGHT
132 constant K-PRIOR   133 constant K-NEXT
134 constant K-HOME    135 constant K-END

: ELAPSED ( ms -- , show the time since an earlier MS@ )   ms@ swap - . ." ms" ;

: AUTO.INIT
    auto.init
    ['] ex.accept is accept
    trace-stack off             \ "trace-stack on" shows the stack after each line
    ms@ rand-seed !
;
