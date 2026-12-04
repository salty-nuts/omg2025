#!/bin/bash
time=`date +"%Y-%m-%d-%H%M%S"`
tar -cvzf plrback/plrfiles-$time.tgz ./plrfiles
tar -cvzf plrback/plrobjs-$time.tgz ./plrobjs
echo done.
