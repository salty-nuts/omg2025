#!/bin/bash
BACKUP_DIR="/home/bear/omg9000/plr_backups"
time=`date '+%m'-'%d'-'%y'`
#tar -cvzf $BACKUP_DIR/omg.player.backup-$time.tgz /home/bear/omg9000/lib/plr*
cp -r  /home/bear/omg9000/lib/plrobjs /home/bear/omg9000/lib/plrback
echo done.
