#!/usr/bin/env python3
from pathlib import Path
import hashlib
root=Path(__file__).resolve().parent.parent
pins={"CompositionExclusions.txt":"2f239196ef3b5b61db5cc476e9bd80f534d15aa1b74e1be1dea5d042a344c85f",
"DerivedCoreProperties.txt":"24c7fed1195c482faaefd5c1e7eb821c5ee1fb6de07ecdbaa64b56a99da22c08",
"GraphemeBreakProperty.txt":"d6b51d1d2ae5c33b451b7ed994b48f1f4dc62b2272a5831e7fd418514a6bae89",
"GraphemeBreakTest.txt":"e2d134d2c52919bace503ebb6a551c1855fe1a1faec18478c78fff254a1793ec",
"UnicodeData.txt":"2e1efc1dcb59c575eedf5ccae60f95229f706ee6d031835247d843c11d96470c",
"emoji-data.txt":"2cb2bb9455cda83e8481541ecf5b6dfda66a3bb89efa3fa7c5297eccf607b72b"}
texts={}
for name,digest in pins.items():
    raw=(root/"unicode/17.0.0"/name).read_bytes();assert hashlib.sha256(raw).hexdigest()==digest,name
    texts[name]=raw.decode("utf-8")
def lines(name):
    for line in texts[name].splitlines():
        body=line.split("#",1)[0].strip()
        if body:yield [part.strip() for part in body.split(";")]
def interval(value):
    parts=value.split("..");return int(parts[0],16),int(parts[-1],16)
def ranges(name,select):
    result=[]
    for fields in lines(name):
        value=select(fields)
        if value is not None:result.append((*interval(fields[0]),value))
    return sorted(result)
props={name:i for i,name in enumerate(("Other","CR","LF","Control","Extend","ZWJ","Regional_Indicator","Prepend","SpacingMark","L","V","T","LV","LVT"))}
tables={"grapheme_ranges":ranges("GraphemeBreakProperty.txt",lambda f:props[f[1]]),
"pictographic_ranges":ranges("emoji-data.txt",lambda f:1 if f[1]=="Extended_Pictographic" else None),
"indic_ranges":ranges("DerivedCoreProperties.txt",lambda f:{"Consonant":1,"Linker":2,"Extend":3}[f[2]] if len(f)>2 and f[1]=="InCB" else None)}
records=[f for f in lines("UnicodeData.txt")];ccc={int(f[0],16):int(f[3]) for f in records if int(f[3])}
tables["combining_ranges"]=[(c,c,value) for c,value in sorted(ccc.items())]
tables["mark_ranges"]=[(int(f[0],16),int(f[0],16),1) for f in records if f[2] in ("Mn","Mc","Me")]
excluded={int(f[0],16) for f in lines("CompositionExclusions.txt")};pairs=[]
for f in records:
    parts=f[5].split();c=int(f[0],16)
    if len(parts)==2 and not parts[0].startswith("<") and c not in excluded:
        a,b=map(lambda x:int(x,16),parts)
        if not ccc.get(a):pairs.append(((a<<21)|b,c))
out="/* Unicode 17.0.0; generated from pinned UCD. See unicode/LICENSE.txt. */\n"
for name,items in tables.items():
    merged=[]
    for lo,hi,value in sorted(items):
        if merged and merged[-1][1]+1==lo and merged[-1][2]==value:merged[-1]=(merged[-1][0],hi,value)
        else:merged.append((lo,hi,value))
    out+=f"static const struct unicode_range {name}[]={{\n"+"".join("{0x%x,0x%x,%u},\n"%row for row in merged)+"};\n"
out+="static const struct unicode_pair composition_pairs[]={\n"+"".join("{0x%xULL,0x%x},\n"%pair for pair in sorted(pairs))+"};\n"
target=root/"build/include/unicode.inc";target.parent.mkdir(parents=True,exist_ok=True);target.write_text(out)
print("OK: Unicode 17.0.0, grapheme/Indic/emoji properties and canonical composition.")
