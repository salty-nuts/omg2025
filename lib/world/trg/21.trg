#2100
wizard mana regen~
1 b 100
~
eval person %self.worn_by%
if %person.room.roomflag(PEACEFUL)%
  halt
end
if (%person.mana% < %person.maxmana%) && (%person.level% < 101)
  nop %person.mana(25)%
  dg_affect %person% spells_damage 5 1
  %send% %person% Some of your mana is restored by %self.shortdesc%.
end
~
#2101
xolotl's block~
0 q 100
~
%send% %actor% Xolotl, the Dog-Headed God growls at you menacingly, and blocks your path.
%echoaround% %actor% Xolotl, the Dog-Headed God growls at %actor.name% menacingly, and blocks %actor.himher%!
return 0
~
#2102
obisian bracer damage~
1 b 100
~
eval person %self.worn_by%
if %person.room.roomflag(PEACEFUL)%
  halt
end
if %person.is_pc% && (%person.level% < 101)
  %send% %person% The spirit of Xolotl empowers you!
  dg_affect %person% damroll 5 1
end
~
#2103
hand of god~
0 k 100
~
if (%self.hitp% < %self.maxhitp% / 4)
  if (%num% < 5)
    %echo% The num is %self.mana%.
    %echo% A heavenly angel descends and miraculously heals %self.name% !
    dg_cast 'hand of god' %self%
    eval num %num% + 1
    global num
  end
end
~
#2104
priest mana regen~
1 b 100
~
eval person %self.worn_by%
if %person.room.roomflag(PEACEFUL)%
  halt
end
if (%person.mana% < %person.maxmana%)
  nop %person.mana(25)%
  dg_affect %person% spells_healing 5 1
  %send% %person% %self.shortdesc% restores some of your mana.  Go forth, shepherd.
end
~
#2105
npc heals to full~
0 k 100
~
eval number 3
if (%self.hitp% < %self.maxhitp% / 2)
  eval heal (%self.maxhitp%-%self.hitp%)
  if (%num% < %number%)
    %echo% 		n
    %echo% 		G%self.name% restores %self.himher%self to full health!		n
    %echo% 		n
    %damage% %self% -%heal%
    eval num %num% + 1
    global num
  end
end
~
#2106
shaman miracle~
0 k 100
~
if (%self.hitp% < %self.maxhitp% / 4)
  eval heal %self.maxhitp% - %self.hitp%
  if (%num% < 5)
    %echo% Huitzilopochtli descends and miraculously heals %self.name% !
    set %self.hitp(%heal%)
    eval num %num% + 1
    global num
  end
end
~
#2107
death touch~
0 k 100
~
eval victim %self.fighting%
eval hurt %victim.hitp% / 4
eval heal %self.hitp% * 2
if (%self.hitp% < %self.maxhitp% / 4)
  if (%num% < 5)
    %echo% 		n
    %echo% 		R%self.name% reaches out a decaying finger and touches %victim.name% !		n
    %echo% 		RYou are disgusted as %self.name% heals %self.himher%self with %victim.name%'s life force.
    %echo% 		n
    %damage% %victim% %hurt%
    %damage% %self% -%heal%
    eval num %num% + 1
    global num
  end
end
~
#2108
Mictlantecuhtli aura of death~
0 k 100
~
set count 0
set temp %self.room.people%
while %temp%
  eval count %count% + 1
  set vict%count% %temp%
  eval temp %temp.next_in_room%
done
if %count% > 0
  eval targetnum %%random.%count%%%
  eval target %%vict%targetnum%%%
  if !%target.is_pc% || %target.pref(NO_HASS)%
    eval targetnum %%random.%count%%%
    eval target %%vict%targetnum%%%
  end
  %send% %target% 	RAn icy wind eminates from %self.name% and your soul is chilled!	n
  %echoaround% %target% 	RAn icy wind eminating from %self.name% blasts %target.name%!	n
  %damage% %target% 10000
end
~
#2109
Mictlan Tendrils Damage Player~
2 b 100
~
set person %self.people%
while (%person%)
  set tmp_target %person.next_in_room%
  if %person.is_pc%
    eval mict (%person.maxhitp% / 10)
    %send% %person.name% 	RTrapped souls in Mictlan coalesce into dark tendrils which drain your life!	n
    %damage% %person% %mict%    
  end
  set person %tmp_target%
done
~
#2110
Mictecacihuatl heals to full~
0 k 100
~
eval number 2
if (%self.hitp% < %self.maxhitp% / 3)
  eval heal (%self.maxhitp%-%self.hitp%)
  if (%num% < %number%)
    %echo% 	n
    %echo% 	R%self.name%, siphons vitality from the departed, mending %self.himher% form!	n
    %echo% 	n
    %damage% %self% -%heal%
    eval num %num% + 1
    global num
  end
end
~
#2111
bard mana regen~
1 b 100
~
eval person %self.worn_by%
if %person.room.roomflag(PEACEFUL)%
  halt
end
if (%person.mana% < %person.maxmana%)
  nop %person.mana(25)%
  dg_affect %person% spells_damage 5 1
  dg_affect %person% spells_affects 5 1
  dg_affect %person% spells_healing 5 1
  dg_affect %person% damroll 5 1   
  %send% %person% You hear a soft song on the wind as %self.shortdesc% restores some mana.
end
~
#2112
sigil blood moon align~
1 b 100
~
if %self.worn_by%
  eval person %self.worn_by%
  if %person.align% > -500
    %send% %person% %self.shortdesc% draws you toward Mictlan, you feel evil.
    eval %person.align(-1000)%
  end
end
~
#2113
Xochiquetzal heals~
0 k 1
~
eval cast %random.100%
if (%self.hitp% < %self.maxhitp% / 2)
  dg_cast 'hand of god' Xochiquetzal
end
~
#2114
Mictlantecuhtli Icy Wind~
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
  %send% %target% 	RAn icy wind eminates from %self.name% and your soul is chilled!	n
  %echoaround% %target% 	RAn icy wind eminating from %self.name% blasts %target.name%!	n
  dg_cast 'slow' %target.name%
  dg_cast 'wither' %target.name%
  switch %random.3%
    case 1
      %damage% %target% 10000
      %damage% %self% -20000
    break
    case 2
      %damage% %target% 12500
      %damage% %self% -20000
    break
    case 3
      %damage% %target% 15000
      %damage% %self% -20000
    break
  done
end
~
#2115
Xolotl Bites~
0 k 100
~
eval room_var %self.room%
set target %room_var.people%
while %target%
  set tmp_target %target.next_in_room%
  if (%target.is_pc%)
    dg_cast 'npc_disarm' %target.name%
  end
set target %tmp_target%
done
~
#2116
obsidian throne~
1 c 100
sit~
if %cmd.mudcommand% == sit && throne /= %arg%
  %echo% You sit down on %self.shortdesc% and you gain knowledge of the souls trapped in Mictlan!
  %echoaround% %actor% %actor.name% sits down on the obsidian throne and %heshe% enters a trance!
  %load% obj 2128 %actor% inv
  %send% %actor% You gain the Key to Life.
  detach 2116 %self.id%
elseif %cmd.mudcommand% == sit && obsidian /= %arg%
  %echo% You sit down on %self.shortdesc% and you gain knowledge of the souls trapped in Mictlan!
  %echoaround% %actor% %actor.name% sits down on the obsidian throne and %heshe% enters a trance!
  %load% obj 2128 %actor% inv
  %send% %actor% You gain the Key to Life.
  detatch 2116 %self.id%
else
  return 0
end
~
#2117
quetzalcoatl heals~
0 k 33
~
eval cast %random.100%
if (%self.hitp% < %self.maxhitp% / 3)
  if (%cast% > 1)
    %echo% %self.name% says, '	cNehuatl Tēōtl ni. Ahmō nicmiqui. Nicmaca yoliztli īpan Mictlan.	n'
    dg_cast 'miracle' %self%
  elseif
    %echo% %self.name% says, '	cNehuatl nicchīhua tlazohcamatiliztli, āxcan nitlāzomaca notēch!	n'
    dg_cast 'hand of god' %self%
  end
end
~
$~
