#!/bin/bash
# run.sh [ff...]: carga la secuencia estandar (codigo, common, mapa) con ffload
cd "$(dirname "$0")"; G=../../gamedata/zone; BIN=${BIN:-./out/ffload}
LIST=("$G/Common/code_pre_gfx_mp.ff" "$G/english/en_code_pre_gfx_mp.ff" "$G/Common/code_post_gfx_mp.ff" "$G/english/en_code_post_gfx_mp.ff" "$G/Common/common_zombie.ff" "$G/english/en_common_zombie.ff" "$G/Common/zombie_pentagon.ff" "$G/english/en_zombie_pentagon.ff")
[ $# -gt 0 ] && LIST=("$@")
perl -e 'alarm 120; exec @ARGV' $BIN "${LIST[@]}"
