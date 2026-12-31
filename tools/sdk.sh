#!/bin/bash
# Holds the SDK headers of other mods in third_party against what their owners have now, on main on GitHub. Ends with 1 when one differs.
# "tools/sdk.sh .." takes the owners' folders beside this one instead: planner, hand-tools and economy.
set -e; cd "$(dirname "$0")/.."; T=$(mktemp -d); trap 'rm -r "$T"' EXIT; bad=0; n=0
while read -r mod repo folder; do
    ours=third_party/$mod/$mod.h; theirs=$T/$mod.h; [ -f "$ours" ] || continue
    n=$((n + 1))
    if [ -n "$1" ]; then cp "$1/$folder/sdk/$mod.h" "$theirs"
    else curl -sSf --retry 3 -o "$theirs" "https://raw.githubusercontent.com/Phelms215/$repo/main/sdk/$mod.h" || { echo "$mod.h: could not get it from $repo"; bad=1; continue; }; fi
    if diff -u --label "$ours" --label "$repo/sdk/$mod.h" "$ours" "$theirs"; then echo "$mod.h: the same as in $repo"; else echo "$mod.h: not the same as in $repo, copy it over and build again"; bad=1; fi
done <<'L'
planner DirtTown-Planner planner
hand_tools DirtTown-HandTools hand-tools
economy DirtTown-Economy economy
L
[ $n != 0 ] || { echo "no SDK header found in third_party"; bad=1; }; exit $bad
