REM > FORMTEST

LIBRARY "FORMS"

LIBRARY "Lib"
PROCform("FORMTEST"):PROCform("TWOTEST")
PROCrun(Main%)
PRINT "ended"
END
DEF PROCGoClick
CASE FNvalue(What%) OF
WHEN 1: PROCtext(Out%,"£é "+FNfixed(3.14159,2)+" "+FNfixed(7,0)+" "+FNlib(4))
WHEN 2: PROCtext(Out%,STR$FNconfirm("Sure?","Really"))
WHEN 3: PROCtext(Out%,FNinput("Name","Who?","Pete"))
WHEN 4: PROCadd(List%,"one"):PROCadd(List%,"two"):PROCitem(List%,0,"ONE"):PROCtext(Out%,FNitem(List%,0)+STR$FNcount(List%)+STR$FNsave(List%,"L.TXT"))
WHEN 5: PROCclear(List%):PROCtext(Out%,STR$FNload(List%,"L.TXT")+FNitem(List%,1)+STR$FNload(List%,"NONE"))
WHEN 6: PROCtext(Out%,STR$FNshow(Two%))
WHEN 7: PROCset(Go%,"Banana",1)
WHEN 8: A%=1/0
WHEN 9: PROCclose(Main%)
WHEN 10: REPEAT UNTIL FALSE
ENDCASE
ENDPROC
DEF PROCByeClose
CanClose%=FNconfirm("Leave?","Now")
ENDPROC
