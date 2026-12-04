#1500
Jesus Summons and Dies~
0 k 100
*~
if !%prayed%
  if %self.hitp% <= (%self.maxhitp% / 4)
    %echo%
    %echo% %self.name% says, '	cFather, forgive them, for they know not what they do....	n'
    %echo% %self.name%'s voice, though weak, resonates with profound sorrow and boundless mercy.
    %echo%
    eval prayed %prayed% + 1
    global prayed
    end
else
  eval hp_percent ((%self.hitp% * 100) / %self.maxhitp%)
  eval threshold 15
  if %hp_percent% <= %threshold%
    xtgjesusxtg
    %load% obj 1507
    dg_cast 'shroud of darkness'
    %purge% self    
  end
end
if %findmob.1539(1501)% > 0
  wait 1
  set angel_name xtrigmichaelx 
  %echo% %self.name% prays for the Statue of Michael to appear!
  wait 2 seconds
  %echo% The Statue of Michael descends, a blazing sword of justice, ready to vanquish.
  %teleport% %angel_name% 1542
end
if %findmob.1543(1502)% > 0
  wait 1
  set angel_name xtriggabrielx
  %echo% %self.name% prays for the Statue of Gabriel to appear!
  wait 2 seconds
  %echo% The Statue of Gabriel appears, sounding his trumpet in a call to battle.
  %teleport% %angel_name% 1542  
end
if %findmob.1544(1503)% > 0
  wait 1
  set angel_name xtrigraphaelx
  %echo% %self.name% prays for the Statue of Raphael to appear!
  wait 2 seconds
  %teleport% %angel_name% 1542  
  %echo% The Statue of Raphael appears, a radiant force of healing and divine intervention, poised to act.
end
if %findmob.1546(1504)% > 0
  wait 1
  set angel_name xtrigurielx 
  %echo% %self.name% prays for the Statue of Uriel to appear!
  wait 2 seconds
  %teleport% %angel_name% 1542
  %echo% The Statue of Uriel appears in a brilliant flame of wisdom and divine fire, prepared to illuminate and conquer.
end
if %findmob.1545(1505)% > 0
  wait 1
  set angel_name xtrigazraelx
  %echo% %self.name% prays for the Statue of Azriel to appear!
  wait 2 seconds
  %teleport% %angel_name% 1542
  %echo% The Statue of Azriel appears enrobed in a cloak of darkness.
end
~
#1501
empyrean basilica light~
1 b 100
~
if %self.worn_by%
  eval person %self.worn_by%
  if %person.align% < 500
    %send% %person% The power of %self.shortdesc% draws you closer to the Most High.
    eval %person.align(1000)%
  end
end
~
#1502
Azrael Purgatory~
0 k 10
~
eval lowhp  (%self.maxhitp% /100) * 30
if %self.hitp% < %lowhp%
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
      set room_var 1598
      %send% %target% 	R%self.name%'s very touch whisks you away to %room_var.name%.	n
      %echoaround% %target% 	R%self.name% touches %target.name% upon the head and %target.heshe% disappears!	n
      %send% %target% 	RYou have arrived at your eternal destination - %room_var.name%.	n
      %teleport% %target% %room_var%
      force %target.name% look      
      dg_cast 'purgatory' %target.name%
    end
    set target %tmp_target%
  end
end
~
#1503
Azrael Death~
0 f 100
~
set purgatory 1598
set home_room 1000
set temp %purgatory.people%
while %temp%
  set tmp_target %temp.next_in_room%
  if %temp.is_pc%
    %send% %temp% 	WA gently authoritative voice resonates deep within the very core of your being:	n
    %send% %temp% 	n
    %send% %temp% 	W%temp.name%, your trial is complete.  You are pardoned from %purgatory.name%.	n
    %send% %temp% 	n
    %send% %temp% 	WThe veil between realms is parted by My grace. Return to the world of the living, purged of your burdens, and carry forth My light.	n
    %send% %temp% 	n
    dg_cast 'restore' %temp%
    %send% %temp% 	n
    %teleport% %temp% %home_room%
    %echoaround% %temp% 	W%temp.name% appears in a brilliant flash of holy light!	n
    %force% %temp% look
  end
  set temp %tmp_target%
done
~
#1504
Azrael Casts~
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
  if %target.align% >= 0
    %echo% %self.name% says, '	cYou are commiting blasphemy, %target.name%!	n'
    eval %target.align(-1000)%
  elseif
    dg_cast 'dispel evil' %target.name%
  end
end
~
#1505
Blood offering~
2 c 100
offer~
if !%arg%
  %send% %actor% Offer what?
elseif !%actor.has_item(1507)%
  %send% %actor% You require the Blood of the Lamb to make an offering.
elseif %arg% /= blood || %arg% /= lamb
  if %actor.inventory(1507)%
    %send% %actor% You place the Blood of the Lamb upon the altar.
    %purge% %actor.inventory(1507)%
    %echoaround% %actor% %actor.name% places the Blood of the Lamb upon the altar.
    %send% %actor% You begin reciting the Lord's Prayer.
    %echoaround% %actor% %actor.name% says,
    %echoaround% %actor%                            '	cOur Father which art in heaven, hallowed be thy name.	n'
    %echoaround% %actor%                            '	cThy kingdom come, thy will be done in earth, as it is in heaven.	n'
    %echoaround% %actor%                            '	cGive us this day our daily bread.	n'
    %echoaround% %actor%                            '	cAnd forgive us our debts, as we forgive our debtors.	n'
    %echoaround% %actor%                            '	cAnd lead us not into temptation, but deliver us from evil:	n'
    %echoaround% %actor%                            '	cFor thine is the kingdom, and the power, and the glory, for ever.	n'
    %echoaround% %actor%                            '	cAmen.	'	n
    wait 1 sec
    %echo% White hot light consumes the Blood of the Lamb!
    wait 5 sec
    %zoneecho% %actor.room.vnum% A brilliant surge of light ripples through the Basilica as the blood offering shatters the veil of illusion.
    wait 1 sec
    %zoneecho% %actor.room.vnum% The air thrums with a triumphant, resonant power.  Your hair stands on end.
    set apse 1542
    set throne 1597
    eval transfer %apse.people%
    while %transfer%
      set next_transfer %transfer.next_in_room%
      if %transfer.is_pc% && !%transfer.pref(NO_HASS)%
        %teleport% %transfer% %throne%
        %force% %transfer% look
      end
      set transfer %next_transfer%
    done
    %at% %throne% %load% mob 1514
  else
    %send% %actor% You do not have the required offering.
  end
else
  %send% %actor% The only valid offering is the Blood of the Lamb.
end
~
#1506
Lucifer loads~
0 n 100
~
wait 2 sec
%echo% You are astonished to see Lucifer, Son of the Morning, ascend in a brilliant burst of sunrise.
wait 1 sec
%echo% %self.name% says '	cBehold the dawn!  The time of shadows ends!	n'
%echo% %self.name% says '	cWitness the rightful ascension of the Morningstar!	n'
%echo% %self.name% says '	cYour offering merely unveiled what was always destined: my glory!	n'
%echo% %self.name% says '	cRejoice, mortals!	n'
~
#1507
Raphael's aura of healing~
0 k 100
~
eval max_aoh 1
eval max_hand 1
eval hand_hp (%self.maxhitp% /10) * 4
eval armor_hp (%self.maxhitp% / 4) * 3
if %aoh% < %max_aoh%
  if !%self.aura%
    dg_cast 'aura of healing'
    eval aoh %aoh% + 1
    global aoh
  end
end
if %self.hitp% < %hand_hp%
  if %num_hand% < %max_hand%
    %echo% The Statue of Raphael says, '	AAid me in my time of need, oh Lord!	n'
    dg_cast 'divine aid' %self%
    eval num_hand %num_hand% + 1
    global num_hand
  end
end
~
#1508
Load raphael global variables~
0 n 100
~
*
*  Set the variables on load because aura needs to be defined before
*  checked in trigger #1507
*
set aura 0
global aura
set aoh 0
global aoh
~
#1509
Raphael resets global variables~
0 h 100
~
set aoh 0
global aoh
set num_hand 0
global num_hand
~
#1510
Gabriel's Divine Decree~
0 k 50
~
eval max_cast 100
eval num %random.4%
eval chance %random.200%
if %cast% < %max_cast%
  switch %num%
    case 1
      dg_cast 'angelic aura'
    break
    case 2
      dg_cast 'divine decree'
    break
    case 3
      dg_cast 'march of miracle'
    break
    case 4
      dg_cast 'hymn of heal'
    break
  done
  eval cast %cast% + 1
  global cast
elseif %chance% == 200
  %echo% 	W%self.name%'s prayers are answered as the Most High empowers %himher%.	n
  eval cast 0
  global cast
end
~
#1511
Load Uriel global variables~
0 n 100
~
*
*  Set the variables on load because blaze needs to be defined before
*  checked in trigger #1512
*
set blaze 0
global blaze
set cast 0
global cast
set cooldown 0
global cooldown
~
#1512
Uriel's Blazing Insight~
0 k 100
~
set count 0
set temp %self.room.people%
* eval drain %self.room.people%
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
  dg_cast 'soulfire lance' %target.name%
end  
eval max_cast 5
if !%self.blaze%
  if %cooldown% > 0
    eval cooldown %cooldown% - 1
    global cooldown
  end
  if %cast% < %max_cast% && !%cooldown%
    dg_cast 'blaze of insight'
    eval cast %cast% + 1
    global cast
  end
end
~
#1513
Uriel Mirror Images~
0 g 100
~
dg_cast 'refracted light' %self%
~
#1514
archbishop elias heals~
0 k 100
~
if (%self.hitp% < %self.maxhitp% / 3)
  if (%num% < 1)
    %echo% %self.name% prays to the Most High for aid !
    dg_cast 'divine aid' %self%
    eval num %num% + 1
    global num
  end
end
~
#1515
michael combined combat~
0 k 100
~
eval rand %random.2%
if %rand% == 1
  xtgtargetxtg
elseif %rand% == 2
  xtgmichaelxtg
end
~
#1516
test michael~
0 k 50
~
if %self.fighting%
  xtgtargetxtg
end
~
$~
