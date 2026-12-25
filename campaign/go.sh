# Prepares the tools, once, then runs PART apart from this shell. Run again after an interruption, it
# goes on from what is done. usage: go.sh PART
set -eu
R=/home/user/coretrace-concurrency-analyzer; W=/tmp/cta; cd $R
if [ "$(git rev-parse --is-shallow-repository)" = true ]; then git fetch -q --unshallow origin; fi
git fetch -q origin main wip/241-r19r fix/handed-storage-may-alias-handle
BASE=18e8f8bda6420c71e22863e6d42a70b5f79ed3f4
[ "$(git log -1 --format='%H %T %P' $BASE)" = "$BASE b3951fff0163b362f4d01521357f81ec8c7d38ef c87fd028888f2f014ac2a7ac97c8dc08e86cb624" ]
for f in setup ci; do git show 0c2fb361c4e6a20afe86d551651f70b4fecd9c0d:scripts/cloud/$f.sh > $W/$f.sh; done
sha256sum -c <<SUMS
50d77340c8352243da739a194760080d827c58611a53715475b1a4f919ce7211  $W/setup.sh
3b87e5c93d773a961c7598f2673fc85764e01d124b74d5f35bde2d7032f7bc03  $W/ci.sh
SUMS
if pgrep -f "[c]ampaign/all.sh" > /dev/null; then echo "already running"; exit 0; fi
[ -e $W/setup.ok ] || { bash $W/setup.sh > $W/setup.log 2>&1 && touch $W/setup.ok; }
git checkout -q --detach $BASE
rm -f $W/all.done
setsid nohup bash $W/campaign/all.sh "-$1" "$1" >> $W/all.log 2>&1 < /dev/null &
sleep 2; pgrep -f "[c]ampaign/all.sh" > /dev/null && echo "started $1"
