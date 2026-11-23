#!/bin/bash
# lldb (abort/crash) sobre la secuencia completa; muestra stop reason y backtrace
cd "$(dirname "$0")"; G=../../gamedata/zone
OPT=-O0 FORCE=1 ./build.sh >/dev/null 2>&1
perl -e 'alarm 90; exec @ARGV' lldb --batch -o "b abort" -o run -o "bt ${1:-12}" -- ./out/ffload "$G/Common/code_pre_gfx_mp.ff" "$G/english/en_code_pre_gfx_mp.ff" "$G/Common/code_post_gfx_mp.ff" "$G/english/en_code_post_gfx_mp.ff" "$G/Common/common_zombie.ff" "$G/english/en_common_zombie.ff" "$G/Common/zombie_pentagon.ff" "$G/english/en_zombie_pentagon.ff" 2>&1 | grep -E "stop reason|frame #"
