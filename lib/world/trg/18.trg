#1800
John Connor QRF~
0 k 10
~
if %self.fighting%
  %zoneecho% %self.room.vnum% 	Y%self.name% shouts, 'I need QRF! Fireteam Whisky!'	n
  %load% mob 1800
end
~
#1801
Fireteam Whisky Soldier - 1800~
0 b 100
~
if !%self.fighting%
  set actor %random.char%
  if %actor.is_pc%
    if %actor.fighting%
      emote screams 'Protect the HVT! Protect the HVT!'
      kill %actor.name%
    end
  end
end
~
$~
