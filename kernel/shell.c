#include <shell.h>
#include <runtime.h>
#include <commands.inc>
size_t shell_count(void) { return sizeof commands/sizeof *commands; }
const struct shell_command *shell_get(size_t n) { return n<shell_count() ? &commands[n]:0; }
bool shell_equal(const char *a,const char *b) {
    while(*a && *b) {
        unsigned char x=(unsigned char)*a++,y=(unsigned char)*b++;
        if(x>='A' && x<='Z') x+='a'-'A';
        if(y>='A' && y<='Z') y+='a'-'A';
        if(x!=y) return false;
    }
    return !*a && !*b;
}
const struct shell_command *shell_find(const char *name) {
    for(size_t i=0;i<shell_count();++i) if(shell_equal(name,commands[i].name)) return &commands[i];
    return 0;
}
enum shell_parse_result shell_parse(char *line,struct shell_words *out) {
    *out=(struct shell_words){0}; char *r=line,*w=line;
    while(*r) {
        while(*r==' ' || *r=='\t') ++r;
        if(!*r) break;
        if(out->argc==SHELL_ARGC) goto limit;
        unsigned int arg=out->argc++; out->argv[arg]=w; char quote=0;
        while(*r) {
            char c=*r++;
            if(quote) {
                if(c==quote) { quote=0; continue; }
                if(c=='\\' && quote=='"') { if(!*r) goto escape; if(*r=='"' || *r=='\\')c=*r++; }
                *w++=c;
            } else {
                if(c==' ' || c=='\t') break;
                if(c=='\'' || c=='"') { quote=c; out->quoted[arg]=true; }
                else if(c=='\\') { if(!*r) goto escape; *w++=*r++; out->quoted[arg]=true; }
                else *w++=c;
            }
        }
        if(quote) { *out=(struct shell_words){0}; return SHELL_PARSE_QUOTES; }
        *w++=0;
    }
    return SHELL_PARSE_OK;
limit: *out=(struct shell_words){0}; return SHELL_PARSE_LIMIT;
escape: *out=(struct shell_words){0}; return SHELL_PARSE_ESCAPE;
}
bool shell_join(const struct shell_words *words,unsigned int start,char *out,size_t capacity) {
    size_t used=0; if(!capacity) return false;
    for(unsigned int i=start;i<words->argc;++i) {
        if(i>start) { if(used+1>=capacity) goto fail; out[used++]=' '; }
        size_t n=strlen(words->argv[i]); if(n>=capacity-used) goto fail;
        memcpy(out+used,words->argv[i],n); used+=n;
    }
    out[used]=0; return true;
fail: out[0]=0; return false;
}
bool shell_help_requested(struct shell_words *words) {
    for(unsigned int i=1;i<words->argc;++i) if(!words->quoted[i]) {
        if(!strcmp(words->argv[i],"--")) {
            for(unsigned int j=i;j+1<words->argc;++j) { words->argv[j]=words->argv[j+1]; words->quoted[j]=words->quoted[j+1]; }
            --words->argc; return false;
        }
        if(!strcmp(words->argv[i],"--help")) return true;
    }
    return false;
}
