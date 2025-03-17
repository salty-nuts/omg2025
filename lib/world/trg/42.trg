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
if %actor.fighting%
  set inroom %actor.room%
  set person %inroom.people%
  %echo% 	RCinderheart, the King of Red Dragons, takes a deep breath and unleashes a torrent of fire!	n
  while (%person%)
    if %person.is_pc%
      eval fire (%person.maxhitp% / 10)
      %send% %person% 	RYour skin burns, crisps and blisters from the dragon fire!	n
      %damage% %person% %fire%
    end
    set person %person.next_in_room%
  done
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
  nop %victim.wait(10)%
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
      %echo% @M%self.name% snarls at %actor.name%!@n
      dg_cast 'betrayal' %actor.name%
    else
      %echo% @M%actor.name% has no sanctuary!@n
    end
  end
end
~
$~
