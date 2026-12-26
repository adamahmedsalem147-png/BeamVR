#!/bin/sh
# Rebuilds car models in background Blender, three at a time. tools/blend.sh [--render] [car ...]
cd "$(dirname "$0")/.."; B="${BLENDER:-/c/Program Files/Blender Foundation/Blender 5.3/blender.exe}"; f=""; [ "$1" = --render ] && { f="--render"; shift; }; [ "$1" = --more ] && { f="--render --more"; shift; }
rc=0; k=0; p=""; for i in ${@:-0 1 2 3 4 5}; do "$B" -b --factory-startup --python-exit-code 1 -P art/cars.py -- $i $f > build/bl$i.log 2>&1 & p="$p $!"; k=$((k+1)); [ $((k%3)) = 0 ] && { for q in $p; do wait $q || rc=1; done; p=""; }; done; for q in $p; do wait $q || rc=1; done
grep -hE "^(CAR|BY)|Error|line [0-9]+, in" build/bl[0-5].log | cut -c1-330; exit $rc
