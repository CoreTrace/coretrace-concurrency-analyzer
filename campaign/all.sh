# Runs parts one after the other, and gathers and pushes what is known after each, to the branch
# wip/241-r19m-results followed by SUFFIX. usage: all.sh SUFFIX PART...   (an empty SUFFIX for none)
. "$(dirname "$0")/env.sh"
SUFFIX=$1; shift
for X in "$@"; do
  bash $C/part-$X.sh > $W/part-$X.log 2>&1
  [ -e $W/$X.done ] || bash $C/part-$X.sh > $W/part-$X-again.log 2>&1
  bash $C/results.sh > $W/results-$X.log 2>&1
  (cd $W/results && git init -q && git add -A &&
   git -c user.name=campaign -c user.email=campaign@invalid commit -qm "Results of the check of wip/241-r19m, part $X" &&
   git push "$(git -C $R remote get-url origin)" HEAD:refs/heads/wip/241-r19m-results$SUFFIX) > $W/push-$X.log 2>&1
  echo "push exit=$?" >> $W/push-$X.log
done
echo done > $W/all.done
