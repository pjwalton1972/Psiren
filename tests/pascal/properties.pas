program Properties;
uses Forms;
type T=object N:integer;S:array[0..3] of string;
 function GetN:integer;procedure SetN(v:integer);
 function GetS(i:integer):string;procedure SetS(i:integer;v:string);
 function GetI(k:integer):longint;procedure SetI(k:integer;v:longint);
 property Num:integer read GetN write SetN;property Raw:integer read N write N;
 property Strs[i:integer]:string read GetS write SetS;default;
 property Two:longint index 2 read GetI write SetI;property Only:integer read GetN;end;
var x:T;p:^T;l:string;
function T.GetN;begin GetN:=N*10 end;procedure T.SetN;begin N:=v div 10;WriteLn('set ',v) end;
function T.GetS;begin GetS:='<'+S[i]+'>' end;procedure T.SetS;begin S[i]:=v end;
function T.GetI;begin GetI:=N*k end;procedure T.SetI;begin N:=v div k;Self.Num:=Num+10 end;
begin
x.Num:=50;WriteLn(x.Num,' ',x.N,' ',x.Raw);x.Raw:=7;WriteLn(x.Num+1);
x[1]:='one';x.Strs[2]:='two'+x[1];WriteLn(x[1],x[2],Length(x[2]),x[2][3]);
x.Two:=30;WriteLn(x.Two,' ',x.N);p:=@x;p^.Num:=p^.Num+100;WriteLn(p^.Num);
with x do begin Num:=20;Strs[0]:='w';WriteLn(Num,Strs[0]);if Num=20 then WriteLn('yes') end;
l:=x[0];WriteLn(l,FloatToStr(3.1400),' ',FixedToStr(2/3,2),' ',StrToFloat(' 12.50 '):0:2,' ',Trim('  a b '),UpperCase('abc'),IntToStr(-5))
end.
