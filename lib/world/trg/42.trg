#4200
King Dragon~
0 g 100
~
if %actor.is_pc%
  emote breathes a cloud of smoke.
  'It is to your credit that you have gotten here.
  emote breathes a stream of fire!
  'But you will not defeat me!
  emote roars so loud that you hear ringing!
  'Your death and destruction awaits!
end
~
#4201
Guard Trigger~
0 g 100
~
emote rears back in surprise.
emote roars 'INTRUDERS!!!'
~
#4202
cinderheart fire breath~
0 k 50
~
if %self.fighting%
  dg_cast 'fire breath'
end
~
#4203
dragon teleports~
0 k 10
~
if %self.fighting%
  set victim %self.fighting%
  %echo% 	M%self.name% flaps %self.hisher% mighty wings, blasting you back with a fierce wind!	n
  %send% %victim% 	MYou land on your behind outside.	n
  %teleport% %victim% 4223
  %victim.wait(5)%
end
~
#4204
dragon disarms~
0 k 100
~
if %self.fighting%
  set actor %random.char%
  if %actor.is_pc%
    if !%actor.affect(sanct)%
      %echo% 	M%self.name% snarls at %actor.name%!	n
      dg_cast 'betrayal' %actor.name%
    else
      %echo% 	M%actor.name% has no sanctuary!	n
    end
  end
end
~
#4205
nekros drains~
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
  dg_cast 'energy drain' %target.name%
end
~
#4206
verdigris acid pools~
2 b 100
~
set person %self.people%
while (%person%)
  set tmp_target %person.next_in_room%
  if %person.is_pc%
    eval acid %person.maxhitp% / 10
    %send% %person% 	RStanding up to your knees in the corrosive water has taken its toll!	n
    %send% %person% 	RThe skin melts off your flesh, you scream in pain!	n
    %damage% %person% %acid%
  end
  set person %tmp_target%
done
~
#4207
verdigris acid breath~
0 k 50
~
if %self.fighting%
  dg_cast 'acid breath'
end
~
#4208
Fulminar Electricity~
0 k 50
~
dg_cast 'lightning breath'
~
#4209
fulminar chain lightning event~
0 g 100
~
dg_cast 'energize'
~
$~
