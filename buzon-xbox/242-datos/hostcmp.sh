# compares base/new twins over every biome region of 4 seeds; usage: hostcmp.sh <newdir> <suffix>
D=../../../buzon-xbox/242-datos; tot=0; bad=0
for s in 20261008 7 999 12345; do while read b x z r; do
 a=$(./out/base/dump_cpp$2.exe tbench $s $x 12 $z | sed 's/.*hash //'); c=$(./out/$1/dump_cpp$2.exe tbench $s $x 12 $z | sed 's/.*hash //')
 tot=$((tot+144)); [ "$a" = "$c" ] || { bad=$((bad+1)); }; echo "seed $s biome $b at $x,$z base $a new $c"; done < $D/biomas-$s.txt; done
echo "chunks $tot regions different $bad"
