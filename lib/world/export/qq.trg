#QQ00
John Connor QRF~
0 k 10
~
* This trigger has been exported 'as is'. This means that vnums
* in this file are not changed, and will have to be edited by hand.
* This zone was number 18 on The Builder Academy, so you
* should be looking for 18xx, where xx is 00-99.
if %self.fighting%
  %zoneecho% %self.room.vnum% 	Y%self.name% shouts, 'I need QRF! Fireteam Whisky!'	n
  %load% mob 1800
end
~
#QQ01
Fireteam Whisky Soldier - 1800~
0 b 100
~
* This trigger has been exported 'as is'. This means that vnums
* in this file are not changed, and will have to be edited by hand.
* This zone was number 18 on The Builder Academy, so you
* should be looking for 18xx, where xx is 00-99.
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
