# Where is the call to `callee` in function `fn` of a -S listing?
#   awk -v fn=NAME -v callee=NAME -f licmcall_loop.awk file.asm
# Prints the number of loops around the call (distinct targets of a backward jump
# that spans it): 0 when it is made once, "none" if the function does not call it.
BEGIN { sec = 0 }
$0 ~ ("^\\._" fn "$") { sec = 1; n = 0; next }
sec && /^\._/ { sec = 0 }
sec {
    n++
    line = $0
    sub(/[ \t]*;.*/, "", line)
    if (line ~ /^L_[A-Za-z0-9_]+:/) { l = line; sub(/:.*/, "", l); lab[l] = n }
    if (line ~ /^[ \t]+(jp|jr|djnz)[ \t]/) {
        t = line; sub(/.*[ \t,]/, "", t)
        if (t in lab) { nr++; rs[nr] = lab[t]; re[nr] = n }
    }
    if (line ~ ("^[ \t]+call[ \t]+_?" callee "$")) { nc++; cl[nc] = n }
}
END {
    if (nc == 0) { print "none"; exit }
    best = 0
    for (i = 1; i <= nc; i++) {
        delete seen
        d = 0
        for (j = 1; j <= nr; j++)
            if (cl[i] >= rs[j] && cl[i] <= re[j] && !(rs[j] in seen)) { seen[rs[j]] = 1; d++ }
        if (d > best) best = d
    }
    print best
}
