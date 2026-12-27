# \N plus a braced name that is no character's (lib/rtl/unicodenames.txt has
# the names): refused at compile time, as CPython does.
s = "a\N{EURO SIGNS}b"
print(s)
