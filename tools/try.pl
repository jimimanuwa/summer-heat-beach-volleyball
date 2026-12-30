# try.pl <unit.c> <function> <outdir> <address> <max> <max per file> [<from regex> <to regex>]: the trial units of `dc try`, with many
# copies of one function in each. In the function, {{a||b||c}} is tried in every way ({{1:a||b}} ... {{1:c||d}}: chosen together) and, with the
# regexes, the lines between the two that match them go in every order (blanks ahead of <to> on its line stay with it; in the
# regexes, ^ and $ match at line ends). Over <max>, a random sample. Alternatives nest ({{a {{b||c}}||d}}: 3 forms, not 4): a nested one
# that the outer choice leaves out stays at its first choice, so every form is distinct. {{{{ is read as {{ {{; a {{...}} with neither || nor
# a label (N:) is C and stays. Alternatives ahead of the function (inlines, types, globals, macros) are tried too: the forms that give the
# same text there share files (up to <max per file>), so each such variant costs one compilation of the unit per file.
my($f,$n,$d,$addr,$max,$per,$from,$to)=@ARGV; undef $/; open F,$f or die; my $s=<F>; $s=~s/\r//g; srand(5);
$s=~/^(?:static )?[a-zA-Z_][^\n;={]*\b\Q$n\E\([^;{]*?\) \{\n.*?^\}\n/ms or die "no function"; my($fn,$a0,$a1)=($&,$-[0],$+[0]);
my $head=substr($s,0,$a0); $head=~s/^#ifdef NON_MATCHING\n(?!.*^#endif)//ms; my $tail=substr($s,$a1);
sub one { my($w,$h)=@_; return $w if $h=~/^(static )?inline|^typedef|^struct|^union|^enum/; return "$h;\n" }
$head=~s#^((?:static )?(?!static inline)[a-zA-Z_][^\n;={]*\([^;{]*?\)) \{\n.*?^\}\n#one($&,$1)#gmse;
$fn=~s/\A(?:static )?/ /; $head=~s/^static ([^\n(]*\b\Q$n\E\([^;]*;)/$1/mg;
# Alternatives become \x01N\x02, innermost first; a {{...}} with neither || nor a label is C ({{1, 2}, {3, 4}}) and stays.
my(@p,%g,@n); my $k=0;
sub alts { my($t)=@_; $$t=~s/\{\{(?=\{\{)/{{ /g; 1 while $$t=~s/\{\{(?:(\d+):)?((?:(?!\{\{|\}\}).)*)\}\}/my($id,$b)=($1,$2); my @a=split(m{\|\|},$b,-1); if(!defined $id && @a<2){ "\x03$b\x04" } else { my $key=defined $id?"g$id":"a".$k++; unless(exists $g{$key}){$g{$key}=scalar @a; push @n,$key} push @p,[$key,\@a]; "\x01".$#p."\x02" }/gse; $$t=~s/\x03/{{/g; $$t=~s/\x04/}}/g; for(@p){ s/\x03/{{/g, s/\x04/}}/g for @{$_->[1]} } }
alts(\$head); alts(\$fn);
my @orders=([]); my($h,$t)=($fn,""); my @l; if($from){ $fn=~/$from\n/m or die "from"; my $i=$+[0]; pos($fn)=$i; $fn=~/$to/gm or die "to"; my $j=$-[0]; my $bol=rindex($fn,"\n",$j-1)+1; $j=$bol if substr($fn,$bol,$j-$bol)=~/^[ \t]*$/; ($h,$t)=(substr($fn,0,$i),substr($fn,$j)); @l=split(/(?<=\n)/,substr($fn,$i,$j-$i)); }
my $fact=1; $fact*=$_ for 1..@l; my $all=1; $all*=$g{$_} for @n; my $dedupe=$all<=1e6; my @canon=(0);
# Distinct forms only: an alternative nested in a choice that is not taken stays at its first choice.
sub used { my($s,$c,$u)=@_; while($s=~/\x01(\d+)\x02/g){ my $key=$p[$1][0]; $u->{$key}=1; used($p[$1][1][$c->{$key}],$c,$u) } }
if($dedupe){ @canon=(); for my $y(0..$all-1){ my(%c,%u); my $z=$y; for(@n){$c{$_}=$z%$g{$_}; $z=int($z/$g{$_})} used($head.$fn,\%c,\%u); push @canon,$y unless grep{!$u{$_}&&$c{$_}}@n } }
my $tot=$fact*($dedupe?@canon:$all); my $c=$tot>$max?$max:$tot; print STDERR $fact*$all," combinations",($tot<$fact*$all?", $tot distinct":""),", $c tried";
sub pick { my($b,$c)=@_; 1 while $b=~s/\x01(\d+)\x02/$p[$1][1][$c->{$p[$1][0]}]/g; return $b }
my(%seen,%forms,@heads,$no); $no=0; open L,">","$d/list.txt"; open Y,">","$d/sym.txt"; open Z,"config/symbols.txt"; print Y <Z>, "\n";
for my $q(0..$c-1){ my $x=$tot>$max?int(rand($tot)):$q; next if $seen{$x}++;
 my $y=$x; my @r=@l; my @o; while(@r){ my $z=$y%@r; $y=int($y/@r); push @o,splice(@r,$z,1) } $y=$canon[$y] if $dedupe; my %c; for(@n){$c{$_}=$y%$g{$_}; $y=int($y/$g{$_})}
 my $hd=pick($head,\%c); push @heads,$hd unless $forms{$hd};
 my $b=pick($h.join("",@o).$t,\%c); $b=~s/\b\Q$n\E\(/${n}__$no(/g; push @{$forms{$hd}},"$b\n"; printf Y "%s__%d = %s;\n",$n,$no,$addr;
 print L "${n}__$no ",join(" ",map{"$_=$c{$_}"}@n)," ",join(" ",map{s/^\s+|\n//gr}@o),"\n"; $no++ }
# The forms that share the text outside the function (all of them, without alternatives there) share files.
my $files=0; for my $hd(@heads){ my $list=$forms{$hd}; for(my $i=0;$i<@$list;$i+=$per){ open O,">",sprintf("%s/m%04d.c",$d,$files++); print O $hd,@$list[$i..($i+$per>@$list?$#$list:$i+$per-1)]; close O } }
print STDERR @heads>1?", ".@heads." variants outside the function":"",", $files files\n";
