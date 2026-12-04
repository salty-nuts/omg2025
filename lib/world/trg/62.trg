#6200
Elstar Blasts Random~
0 k 50
~
eval cast %random.10%
eval room_var %self.room%
set target %room_var.people%
while %target%
  set tmp_target %target.next_in_room%
  if (%target.is_pc%)
    if (%cast% > 5)
      dg_cast 'eldritch blast' %target.name%
    else
      dg_cast 'disruption' %target.name%   
    end
  end
set target %tmp_target%
done
~
#6201
Elstar Summons~
0 k 25
~
if %self.fighting%
  %echo% 	Y%self.name% makes a magical hand gesture and a mutant ...thing appears!'	n
  %load% mob 6214
end
~
#6202
Magic User Debuffs~
0 k 100
~
if (%self.fighting%)
  dg_cast 'betray' %actor.name%
  dg_cast 'blind' %actor.name%
  dg_cast 'curse' %actor.name%
  dg_cast 'slow' %actor.name%
  dg_cast 'wither' %actor.name% 
  dg_cast 'paralyze' %actor.name%
end
~
#6203
Mutant Orc Guard - 6214~
0 b 100
~
if !%self.fighting%
  set actor %random.char%
  if %actor.is_pc%
    if %actor.fighting%
      %echo% 	Y%self.name% screams 'I was created for this!  BREAK THEM!  NONE SURVIE!'	n
      kill %actor.name%
    end
  end
end
~
#6204
Runestone of Forbidden Magic~
1 b 100
~
if %self.worn_by%
  eval person %self.worn_by%
  if %person.align% > -500
    %send% %person% The %self.shortdesc% taints your soul.
    eval %person.align(-1000)%
  end
end
~
#6205
Gorfax Smash~
0 k 50
~
set count 0
set temp %self.room.people%
while %temp%
  if !%temp.is_pc% || %temp% == %self%
    eval temp %temp.next_in_room%
    continue
  end
  if %temp.fighting% && %temp.is_pc%
    eval count %count% + 1
    set vict%count% %temp%
  end
  eval temp %temp.next_in_room%
done
if %count% > 0
  eval targetnum %%random.%count%%%
  eval target %%vict%targetnum%%%
  if (%target.is_pc%)
    %echo% 	R%self.name% slams the ground and you stagger backwards!	n
    %send% %target% 	RYou lose your balance and fall over, you are DAZED!	n
    %echoaround% %target% 	RYou notice %target.name% is dazed after falling down.	n
    %damage% %target% 10000
    dg_affect %target% dazed-du on 1
    %target.wait(6)%
  end
  set target %tmp_target%
end
~
#6206
zugrala casts~
0 k 100
~
set count 0
set temp %self.room.people%
while %temp%
  if !%temp.is_pc% || %temp% == %self%
    eval temp %temp.next_in_room%
    continue
  end
  if %temp.fighting% && %temp.is_pc%
    eval count %count% + 1
    set vict%count% %temp%
  end
  eval temp %temp.next_in_room%
done
if %count% > 0
  eval targetnum %%random.%count%%%
  eval target %%vict%targetnum%%%
  switch %random.5%
    case 1
    dg_cast 'fear' %target.name%
  break
  case 2
    dg_cast 'earthquake'
  break
  case 3
    dg_cast 'nightmare' %target.name%
  break
  case 4
    dg_cast 'symbol of pain'
  break
  case 5
    dg_cast 'shamanic curse' %target.name%
  break
end
~
#6207
elstar dies~
0 f 100
~
%echo% %self.name% says, '	cYou got the best of me, but I am not done with you!	n'
%load% mob 6216
~
#6208
giant mutant orc equipment load~
0 n 100
~
%load% obj 6222 %self% hands
~
#6217
new trigger~
0 n 100
~
%load% obj 6201 %self% inv
%echo% This trigger commandlist is not complete!
~
$~
