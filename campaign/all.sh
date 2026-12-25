# Runs parts one after the other. What is known is gathered and pushed every 40 minutes and after each part, to
# the branch wip/241-r19r-results followed by SUFFIX. usage: all.sh SUFFIX PART...   (an empty SUFFIX for none)
. "$(dirname "$0")/env.sh"
SUFFIX=$1; shift
gather() { # WHAT: one at a time
  ( flock 9
    bash $C/results.sh > $W/gather.log 2>&1
    cd $W/results && git init -q && git add -A &&
    git -c user.name=campaign -c user.email=campaign@invalid commit -qm "Results of the check of wip/241-r19r, part $1" &&
    git push "$(git -C $R remote get-url origin)" HEAD:refs/heads/wip/241-r19r-results$SUFFIX
    echo "$(date -u +%H:%M:%S) push of $1 exit=$?" ) 9> $W/gather.lock >> $W/push.log 2>&1; }
for X in "$@"; do
  while sleep 2400; do gather "$X, so far"; done &
  so_far=$!
  [ -e $W/$X.done ] || bash $C/part-$X.sh >> $W/part-$X.log 2>&1
  ( flock 9; kill $so_far ) 9> $W/gather.lock
  gather $X
done
echo done > $W/all.done
