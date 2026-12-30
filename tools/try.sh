# try.sh -- `dc try`, sourced by dc: scores many forms of one function, hundreds a second (see tools/try.pl)
#   ./dc try <file.c> <function> [top] [max] [<from regex> <to regex>]
#   ./dc try -d <function> <number> [context]     aligned diff of one form of the last run: the N of <function>__N
# <file.c> is a copy of the unit, anywhere, with the {{a||b}} in it: in the function, or ahead of it (inlines, types, globals; see
# tools/try.pl). TAG=x keeps runs apart.
# Each form shows the similarity and `-a +b`, the lines of `./dc try -d <function> <n> 0` (instructions out of the alignment).
# Then `registers aside -c +d`: the same count with the register fields blind (see tools/matchobj.c); 0 there means only registers differ.
# Each form scores as if alone in its file (the same as with PER=1; see tools/matchobj.c).
# SORT=diff ranks by a + b (fewest first, ties by similarity); SORT=regs by c + d, ties by a + b; the default ranks by similarity.

if [ "$1" = -d ]; then
    f=$2; n=$3; d=build/try$TAG.$f; a=$(address_of "$f"); o=$(grep -lE -- "\b${f}__$n\(" "$d"/m*.c 2>/dev/null | head -1); [ -n "$o" ] || { echo "no form $n of $f in the last run ($d)" >&2; exit 2; }; mkdir -p "$d/x"; rm -f "$d"/x/*.bin
    build/bin/matchobj.exe -r "$RETAIL" -f config/functions.csv -s "$d/sym.txt" -d "${f}__$n" "$d/x" "${o%.c}.o" | grep -w -- "${f}__$n" | grep -v ^ALIAS
    [ -s "$d/x/mine.bin" ] || { echo "no form $n of $f in the last run ($d)" >&2; exit 2; }
    for s in mine retail; do "$OBJDUMP" -D -b binary -m mips:5900 -EL --adjust-vma="$a" "$d/x/$s.bin" 2>/dev/null | tail -n +7 | cut -f1,3- | tr "\t" " " | relative > "$d/x/$s.txt"; done
    diff -d -U"${4:-2}" "$d/x/mine.txt" "$d/x/retail.txt" | tail -n +3
    exit 0
fi
[ -f "$1" ] && [ -n "$2" ] || { sed -n '2,/^$/s/^# *//p' tools/try.sh >&2; exit 2; }
case ${SORT:-pct} in pct|diff|regs) ;; *) echo "SORT=$SORT: use SORT=diff, SORT=regs or nothing" >&2; exit 2;; esac
f=$2; d=build/try$TAG.$f; a=$(address_of "$f"); [ -n "$a" ] || { echo "unknown: $f" >&2; exit 2; }
rm -rf "$d"; mkdir -p "$d"
perl tools/try.pl "$1" "$f" "$d" "$a" "${4:-2000}" "${PER:-60}" "$5" "$6" || exit 1
ls "$d"/m*.c | xargs -P "${JOBS:-12}" -I{} bash -c 'compile {} '"$d"' -DNON_MATCHING' 2>&1 | grep -vE 'warning|In function|^ *from|included' | sed 's/^[^:]*:[0-9]*//' | sort | uniq -c | sort -rn | head -5
export RETAIL
ls "$d"/m*.o | xargs -P "${JOBS:-12}" -I{} bash -c 'build/bin/matchobj.exe -r "$RETAIL" -f config/functions.csv -s '"$d"'/sym.txt {} | grep -E "^ *(MATCH|[0-9.]+%) .*'"$f"'__" | tr -d "\r" | cut -c1-200' |
    sed -E 's/^ *MATCH/100 MATCH/' > "$d/scores.txt"
if [ "${SORT:-pct}" = pct ]; then
    sort -s -k1,1 -rn "$d/scores.txt" > "$d/all.txt"
else                                                  # keys a + b and c + d in front (0 for a match), then dropped
    awk '{ k = r = 0; if (match($0, /, -[0-9]+ \+[0-9]+,/)) { split(substr($0, RSTART + 3, RLENGTH - 4), p, / \+/); k = p[1] + p[2] }
          if (match($0, /registers aside -[0-9]+ \+[0-9]+/)) { split(substr($0, RSTART + 17, RLENGTH - 17), p, / \+/); r = p[1] + p[2] }
          print (ENVIRON["SORT"] == "regs" ? r "\t" k : k "\t0") "\t" $0 }' "$d/scores.txt" |
        sort -s -t "$(printf '\t')" -k1,1n -k2,2n -k3,3rn | cut -f3- > "$d/all.txt"
fi
echo "$(wc -l < "$d/all.txt") scored"
awk 'NR == FNR { k = $1; $1 = ""; l[k] = $0; next } { for (i = 1; i <= NF; i++) if ($i in l) print $0 " |" l[$i] }' "$d/list.txt" <(head -"${3:-10}" "$d/all.txt")
