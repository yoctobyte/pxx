"""cxx_lang.py "HEADERS..." : count C++ language keywords in each header after g++ -E,
exceptions/RTTI on and off (the census table of what -fno-exceptions removes)."""
import subprocess,re,sys,collections
H=sys.argv[1].split()
kw=['try','catch','throw','typeid','dynamic_cast','noexcept','constexpr','static_assert','decltype','alignas','thread_local','virtual','operator','template','typename','concept','requires','co_await','if constexpr']
tot={}
for mode,extra in (('eh',[]),('noeh',['-fno-exceptions','-fno-rtti'])):
    c=collections.Counter(); per=collections.defaultdict(set)
    for h in H:
        g=subprocess.run(['g++','-std=c++17','-E','-P','-x','c++','-']+extra,input=f'#include <{h}>\n',capture_output=True,text=True).stdout
        for k in kw:
            n=len(re.findall(r'\b'+k.replace(' ',r'\s+')+r'\b',g))
            if n: c[k]=max(c[k],n); per[k].add(h)
    tot[mode]=(c,per)
for k in kw:
    print(f"{k:14s} eh: {tot['eh'][0][k]:6d} max/hdr in {len(tot['eh'][1][k]):2d} hdrs   noeh: {tot['noeh'][0][k]:6d} in {len(tot['noeh'][1][k]):2d} hdrs")
