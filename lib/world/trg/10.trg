#1000
Ymir Gives Equipment~
0 g 100
~
* By Salty
if %actor.is_pc% && %actor.level% < 50
  wait 2 sec
  if !%actor.eq(*)%
    say get some clothes on! Here, I will help.
    %load% obj 1000 %actor% light
    %load% obj 1001 %actor% rfinger
    %load% obj 1001 %actor% lfinger
    %load% obj 1002 %actor% neck1
    %load% obj 1002 %actor% neck2
    %load% obj 1003 %actor% body
    %load% obj 1004 %actor% head
    %load% obj 1005 %actor% feet
    %load% obj 1006 %actor% legs
    %load% obj 1007 %actor% hands
    %load% obj 1008 %actor% arms
    %load% obj 1013 %actor% shield
    %load% obj 1009 %actor% about
    %load% obj 1010 %actor% waist
    %load% obj 1011 %actor% rwrist
    %load% obj 1011 %actor% lwrist
    %load% obj 1012 %actor% wield
    %load% obj 1014 %actor% face
    %load% obj 1017 %actor% float
    %load% obj 1016 %actor% inv
    %load% obj 1012 %actor% inv
    %load% obj 1015 %actor% inv
    %load% obj 1015 %actor% inv
    halt
  end
end
~
#1001
Ymir Greeting~
0 g 100
~
if %actor.is_pc%
nop    say 	cWelcome back to the Beginning, %actor.name%.	n
  if %actor.level% < 50
    say 	c%actor.name%, I have bestowed equipment upon you to aid in your journey.	n
    %load% obj 1000 %actor% light
    %load% obj 1001 %actor% rfinger
    %load% obj 1001 %actor% lfinger
    %load% obj 1002 %actor% neck1
    %load% obj 1002 %actor% neck2
    %load% obj 1003 %actor% body
    %load% obj 1004 %actor% head
    %load% obj 1005 %actor% feet
    %load% obj 1006 %actor% legs
    %load% obj 1007 %actor% hands
    %load% obj 1008 %actor% arms
    %load% obj 1013 %actor% shield
    %load% obj 1009 %actor% about
    %load% obj 1010 %actor% waist
    %load% obj 1011 %actor% rwrist
    %load% obj 1011 %actor% lwrist
    %load% obj 1012 %actor% inv
    %load% obj 1014 %actor% face
    %load% obj 1017 %actor% float
    %load% obj 1016 %actor% inv
    %load% obj 1012 %actor% inv
    %load% obj 1015 %actor% inv
    %load% obj 1015 %actor% inv
  end
end
~
#1002
Cast Debuff~
0 k 100
~
eval rand %random.20%
if %self.fighting%
  set inroom %self.room%  
  set person %inroom.people%
  while (%person%)
    if %person.is_pc%
      if (%rand% > 1)
        dg_cast 'betrayal' %person.name%
      elseif (%rand% > 12)
        dg_cast 'wither' %person.name%
      elseif (%rand% > 9)
        dg_cast 'slow' %person.name%
      elseif (%rand% > 6)
        dg_cast 'paralyze' %person.name%
      elseif (%rand% > 3)
        dg_cast 'curse' %person.name%
      else
        dg_cast 'blind' %person.name%
      end
    set person %person.next_in_room%  
  done
end
~
#1005
float recall ability~
1 c 7
re~
* By Salty
if %cmd% == recall
  eval teleporter_return_room %actor.room.vnum%
  remote  teleporter_return_room %actor.id%
  %send% %actor% You recall back to The Beginning.
  %echoaround% %actor% %actor.name% recalls back to The Beginning.
  %teleport% %actor% 1000
  %force% %actor% look
  %echoaround% %actor% %actor.name% appears back in The Beginning.
else
  return 0
end
~
#1006
Mob Restore~
0 k 100
~
eval dam %self.maxhitp%
%damage% %self% -%dam%
~
#1008
test new char eq~
2 s 100
~
wait 1 sec
if %actor.is_pc% && %actor.level% < 25
  if !%actor.eq(*)%
    %echo% %actor.name%, it does not appear you have any equipment.
    %load% obj 1000 %actor% light
    %load% obj 1001 %actor% rfinger
    %load% obj 1001 %actor% lfinger
    %load% obj 1002 %actor% neck1
    %load% obj 1002 %actor% neck2
    %load% obj 1003 %actor% body
    %load% obj 1004 %actor% head
    %load% obj 1005 %actor% feet
    %load% obj 1006 %actor% legs
    %load% obj 1007 %actor% hands
    %load% obj 1008 %actor% arms
    %load% obj 1013 %actor% shield
    %load% obj 1009 %actor% about
    %load% obj 1010 %actor% waist
    %load% obj 1011 %actor% rwrist
    %load% obj 1011 %actor% lwrist
    %load% obj 1012 %actor% inv
    %load% obj 1014 %actor% face
    %load% obj 1017 %actor% float
    %load% obj 1016 %actor% inv
    %load% obj 1012 %actor% inv
    %load% obj 1015 %actor% inv
    %load% obj 1015 %actor% inv
    wait 1 sec    
    %force% %actor% eq all
    wait 1 sec
    %force% %actor% inventory
    wait 1 sec
    %echo% %actor.name%, the gods have equipped you for exploration. 
    halt
  end
end
~
#1009
ymir heals and removed debuffs~
0 c 100
healme~
if %cmd% == healme
  eval amount %actor.maxhitp%
  %damage% %actor% -%amount%
  dg_cast 'cure blind' %actor.name%
  dg_cast 'remove curse' %actor.name%
  dg_cast 'remove poison' %actor.name%
  dg_cast 'cure wither' %actor.name%
  dg_cast 'cure slow' %actor.name%
  dg_cast 'cure para' %actor.name%
  %send% %actor% Your soul feels cleansed and refreshed.
else
  return 0
end
~
#1010
Newbie Teleporter~
2 c 3
teleport~
wait 1 sec
set jade 401
set jade_z 4
set farm 500
set farm_z 5
set chess 3600
set chess_z 36
set elcardo 10609
set elcardo_z 106
if !%arg%
  *they didnt type a location
  set fail 1
else
  %send% %actor% You attempt to open a portal.
  %echoaround% %actor% %actor.name% attempts to open a portal.
  *take the first word they type after the teleport command
  *compare it to a variable above
  eval loc %%%arg.car%%%
  if !%loc%
    *they typed an invalid location
    set fail 1
  end
end
if %fail%
  %send% %actor% Your attempt to portal fails.
  %echoaround% %actor% %actor.name%'s attempt to portal fails.
  halt
end
eval home %actor.room.vnum%
%teleport% %actor% %loc%
eval zname %actor.room.zonename%
%teleport% %actor% %home%
%echoaround% %actor% %actor.name% opens a portal and %actor.heshe% steps into another realm.
wait 1 sec
%send% %actor% You step into a portal to the %zname%.
%teleport% %actor% %loc%
%echoaround% %actor% %actor.name% steps out of space and time.
wait 1 sec
%send% %actor% You step out of a portal into the %actor.room.zonename%.
%force% %actor% look
~
#1011
Mid Level Teleporter~
2 c 3
teleport~
wait 1 sec
set pyramid 5300
set pyramid_z 53
set arena 2000
set arena_z 20
set caves 16999
set caves_z 169
set ant 4600
set ant_z 46
set tower 2200
set tower_z 22
if !%arg%
  *they didnt type a location
  set fail 1
else
  %send% %actor% You attempt to open a portal.
  %echoaround% %actor% %actor.name% attempts to open a portal.
  *take the first word they type after the teleport command
  *compare it to a variable above
  eval loc %%%arg.car%%%
  if !%loc%
    *they typed an invalid location
    set fail 1
  end
end
if %fail%
  %send% %actor% Your attempt to portal fails.
  %echoaround% %actor% %actor.name%'s attempt to portal fails.
  halt
end
eval home %actor.room.vnum%
%teleport% %actor% %loc%
eval zname %actor.room.zonename%
%teleport% %actor% %home%
%echoaround% %actor% %actor.name% opens a portal and %actor.heshe% steps into another realm.
wait 1 sec
%send% %actor% You step into a portal to the %zname%.
%teleport% %actor% %loc%
%echoaround% %actor% %actor.name% steps out of space and time.
wait 1 sec
%send% %actor% You step out of a portal into the %actor.room.zonename%.
%force% %actor% look
~
#1012
High Level Teleporter~
2 c 3
teleport~
wait 1 sec
set basilica 1527
set basilica_z 15
set nuclear 1800
set nuclear_z 18
set aztec 2100
set aztec_z 21
set dragon 4200
set dragon_z 42
set enclave 6200
set enclave_z 62
set dwarven 6500
set dwarven_z 65
set wyvern 14000
set wyvern_z 140
if !%arg%
  *they didnt type a location
  set fail 1
else
  %send% %actor% You attempt to open a portal.
  %echoaround% %actor% %actor.name% attempts to open a portal.
  *take the first word they type after the teleport command
  *compare it to a variable above
  eval loc %%%arg.car%%%
  if !%loc%
    *they typed an invalid location
    set fail 1
  end
end
if %fail%
  %send% %actor% Your attempt to portal fails.
  %echoaround% %actor% %actor.name%'s attempt to portal fails.
  halt
end
eval home %actor.room.vnum%
%teleport% %actor% %loc%
eval zname %actor.room.zonename%
%teleport% %actor% %home%
%echoaround% %actor% %actor.name% opens a portal and %actor.heshe% steps into another realm.
wait 1 sec
%send% %actor% You step into a portal to the %zname%.
%teleport% %actor% %loc%
%echoaround% %actor% %actor.name% steps out of space and time.
wait 1 sec
%send% %actor% You step out of a portal into the %actor.room.zonename%.
%force% %actor% look
~
#1013
zone name test~
0 g 100
~
%echo% The zone name is %self.room.zonename%
~
#1014
spells on greet test~
0 g 100
~
* By Rumble of The Builder Academy    tbamud.com 9091
* Cast a random spell on players that enter. But, only if they are not already
* affected and only 10 percent of the time.
switch %random.2%
  case 1
    if !%actor.affect(aegis-prot-du)%
      say don't have aegis 
      dg_cast 'aegis of protection' %actor%
    end
  break
  case 2
    if !%actor.affect(purgatory-du)%
      say you don't have purgatory
      dg_cast 'purgatory' %actor%
    end
  break
  default
    say whoops!
  break
done
~
#1098
guild guard example~
0 q 100
~
if %direction% == east
  if %actor.class% == Priest || %actor.class% == Wizard
    %send% %actor% Welcome to the secret Magic User & Cleric hideout!
    %echoaround% %actor% %actor.name% slips into a secret door and is gone.
  else
    %send% %actor% The guard humiliates you, and blocks your way.
    %echoaround% %actor% The guard humiliates %actor.name%, and blocks %actor.hisher% way.
    return 0
  end
end
~
#1099
Ymir Shop~
0 c 100
*~
if %cmd.mudcommand% == list
  *
  %send% %actor%  ##   Available   Item                                 Cost in Gold Coins
  %send% %actor% -------------------------------------------------------------------------
  %send% %actor%   1)  Unlimited   Scroll of Identify                                 Free
  %send% %actor%   2)  Unlimited   Scroll of Recall                                   Free
  %send% %actor%   3)  Unlimited   Biscuit of Hard Tack                               Free
  %send% %actor%   4)  Unlimited   Waterskin                                          Free
  *
elseif %cmd.mudcommand% == buy
  if identify /= %arg% || %arg% == 1
    set item 1099
    %load% obj %item% %actor% inv
    tell %actor.name% here is your Scroll of Identify.
    nop %actor.gold(-%item_cost%)%
  end
  if recall /= %arg% || %arg% == 2
    set item 1098
    %load% obj %item% %actor% inv
    tell %actor.name% here is your Scroll of Recall.
    nop %actor.gold(-%item_cost%)%
  end
  if hard /= %arg% || tack /= %arg% || biscuit /= %arg% || %arg% == 3
    set item 1097
    %load% obj %item% %actor% inv
    tell %actor.name% here is your hard tack biscuit.
    nop %actor.gold(-%item_cost%)%
  end
  if water /= %arg% || skin /= %arg% || waterskin /= %arg% || %arg% == 4
    set item 1096
    %load% obj %item% %actor% inv
    tell %actor.name% here is your waterskin.
    nop %actor.gold(-%item_cost%)%
  end
elseif %cmd.mudcommand% == sell
  tell %actor.name% I don't want anything you have.
else
  return 0
end
~
$~
