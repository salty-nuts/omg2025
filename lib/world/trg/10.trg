#1000
Ymir Gives Equipment~
0 g 100
~
* By Salty
if %actor.is_pc% && %actor.level% < 101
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
wait 1 sec
say Welcome back to The Beginning, %actor.name%.
wait 1 sec
if %actor.is_pc% && %actor.level% < 101
  wait 1 sec
  if !%actor.eq(*)%
    say %actor.name%, I have bestowed equipment upon you to aid in your journey.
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
set farm 500
set chess 3600
set elcardo 10609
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
%echoaround% %actor% %actor.name% opens a portal and %actor.heshe% steps into another realm.
%teleport% %actor% %loc%
%force% %actor% look
%echoaround% %actor% %actor.name% steps out of space and time.
~
#1011
Mid Level Teleporter~
2 c 3
teleport~
wait 1 sec
set pyramid 5300
set arena 2000
set caves 16999
set ant 4600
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
%echoaround% %actor% %actor.name% opens a portal and %actor.heshe% steps into another realm.
%teleport% %actor% %loc%
%force% %actor% look
%echoaround% %actor% %actor.name% steps out of space and time.
~
#1012
High Level Teleporter~
2 c 3
teleport~
wait 1 sec
set nuclear 1800
set aztec 2100
set dragon 4200
set dwarven 6500
set wyvern 14000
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
%echoaround% %actor% %actor.name% opens a portal and %actor.heshe% steps into another realm.
%teleport% %actor% %loc%
%force% %actor% look
%echoaround% %actor% %actor.name% steps out of space and time.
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
