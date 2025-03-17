#16900
shaman miracle~
0 k 100
~
if (%self.hitp% < %self.maxhitp% / 4)
  if (%num% < 5)
    %echo% A %self.name% calls on %self.hisher% gods for healing!
    dg_cast 'miracle' %self%
    eval num %num% + 1
    global num
  end
end
~
$~
