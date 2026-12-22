# asorti for mawk (GRUB's genmoddep.awk uses gawk's): sort src's indices
# into dst[1..n] (string order), return n.
function asorti(src, dst,   k, n, i, j, t) {
  n = 0
  for (k in src) dst[++n] = k
  for (i = 2; i <= n; i++) {
    t = dst[i]
    for (j = i - 1; j >= 1 && dst[j] > t; j--) dst[j + 1] = dst[j]
    dst[j + 1] = t
  }
  return n
}
