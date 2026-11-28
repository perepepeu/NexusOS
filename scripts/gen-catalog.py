#!/usr/bin/env python3
"""Build locale catalogs and the one command registry, offline and deterministically."""
from pathlib import Path
import json,re
root=Path(__file__).resolve().parent.parent
locales={name:json.loads((root/f"locales/{name}.json").read_text()) for name in ("en-US","pt-BR")}
commands=[]
options={}
for line in (root/"locales/options.tsv").read_text().splitlines():
    if not line or line.startswith("#"):continue
    name,pt,en=line.split(";");assert name not in options;options[name]={"pt-BR":pt,"en-US":en}
for line in (root/"locales/commands.tsv").read_text().splitlines():
    if not line or line.startswith("#"):continue
    name,group,low,high,paths,syntax,pt,en,example=line.split(";")
    assert re.fullmatch(r"[a-z][a-z0-9]*",name) and name not in [c[0] for c in commands]
    ident="CMD_"+name.upper();commands.append((name,group,int(low),int(high),int(paths),ident))
    for locale,description in (("pt-BR",pt),("en-US",en)):
        translated_syntax=syntax
        if locale=="en-US":
            for ptword,enword in (("NOME_OU_CAMINHO","NAME_OR_PATH"),("CAMINHO","PATH"),("DIRETORIO","DIRECTORY"),("DISCO","DISK"),("SETORES","SECTORS"),("TEXTO","TEXT"),("ORIGEM","SOURCE"),("DESTINO","DESTINATION"),("ESCALA","SCALE"),("comando","command"),("texto","text")):
                translated_syntax=translated_syntax.replace(ptword,enword)
        locales[locale][ident+"_DESC"]=description;locales[locale][ident+"_SYNTAX"]=translated_syntax;locales[locale][ident+"_EXAMPLE"]=example
        locales[locale][ident+"_OPTIONS"]=options.get(name,{}).get(locale,"")+"\n" if name in options else ""
assert set(options)<=set(c[0] for c in commands)
keys=sorted(locales["en-US"])
assert all(re.fullmatch(r"[A-Z][A-Z0-9_]*",key) for key in keys)
for key,text in locales["pt-BR"].items():
    assert key in locales["en-US"],key
    assert re.findall(r"%(?:llu|[suxp%])",text)==re.findall(r"%(?:llu|[suxp%])",locales["en-US"][key]),key
out=root/"build/include";out.mkdir(parents=True,exist_ok=True)
(out/"messages.h").write_text("#ifndef NEXUS_MESSAGES_H\n#define NEXUS_MESSAGES_H\nenum message_id {\n"+"".join(f"    M_{key},\n" for key in keys)+"    MESSAGE_COUNT\n};\n#endif\n")
data="/* Generated from locales; UTF-8, never a format supplied by a user. */\n"
for name,symbol in (("en-US","en"),("pt-BR","pt")):
    data+=f"static const char *const messages_{symbol}[MESSAGE_COUNT]={{\n"
    for key in keys:data+=f"    [M_{key}]="+(json.dumps(locales[name][key],ensure_ascii=False) if key in locales[name] else "0")+",\n"
    data+="};\n"
(out/"messages.inc").write_text(data)
(out/"commands.inc").write_text("static const struct shell_command commands[]={\n"+"".join(
    '{"%s",SHELL_%s,%s,%s,%s,M_%s_DESC,M_%s_SYNTAX,M_%s_EXAMPLE,M_%s_OPTIONS},\n'%(name,group.upper(),lo,hi,paths,ident,ident,ident,ident)
    for name,group,lo,hi,paths,ident in commands)+"};\n")
print(f"OK: {len(commands)} comandos, {len(keys)} IDs, pt-BR/en-US e fallback.")
