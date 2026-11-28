#include <completion.h>
#include <runtime.h>
/* Decode only the token under the caret, tolerating an unfinished quote. */
bool completion_begin(struct completion *c,const char *line,size_t cursor) {
    memset(c,0,sizeof *c);size_t n=strlen(line),i=0,arg=0;
    if(n>=SHELL_LINE || cursor>n)return false;
    while(i<=n){
        while(line[i]==' ' || line[i]=='\t')++i;
        size_t start=i,used=0;char quote=0;
        while(line[i] && (quote || (line[i]!=' ' && line[i]!='\t'))){
            char b=line[i++];
            if(b=='\\' && quote!='\'' && (!quote || line[i]=='"' || line[i]=='\\')){
                if(line[i]){if(i<cursor)c->prefix[used++]=line[i];++i;}continue;
            }
            if((b=='\'' || b=='"') && (!quote || quote==b)){quote=quote ? 0:b;continue;}
            if(i<=cursor)c->prefix[used++]=b;
        }
        if(cursor>=start && cursor<=i){c->prefix[used]=0;c->start=start;c->end=i;c->argument=arg;return true;}
        c->prefix[0]=0;if(!line[i])break;++arg;
    }
    return false;
}
void completion_add(struct completion *c,const char *candidate) {
    size_t prefix=strlen(c->prefix),n=strlen(candidate);
    if(n>=SHELL_LINE || n<prefix || strncmp(candidate,c->prefix,prefix))return;
    if(!c->matches)memcpy(c->common,candidate,n+1);
    else {size_t i=0;while(c->common[i] && c->common[i]==candidate[i])++i;
        while(i && ((unsigned char)c->common[i]&0xc0)==0x80)--i;
        c->common[i]=0;}
    ++c->matches;
    if(c->listed<COMPLETION_LIST)memcpy(c->names[c->listed++],candidate,n+1);
}
bool completion_apply(const struct completion *c,char *line,size_t capacity,size_t *cursor) {
    if(!c->matches || strlen(c->common)<strlen(c->prefix))return false;
    char encoded[SHELL_LINE*2];size_t used=0,n=strlen(line),m=strlen(c->common);
    for(size_t i=0;i<m;++i){char b=c->common[i];
        if(b==' ' || b=='\t' || b=='\\' || b=='\'' || b=='"')encoded[used++]='\\';
        encoded[used++]=b;}
    if(c->matches==1 && m && c->common[m-1]!='/' && line[c->end]!=' ')encoded[used++]=' ';
    if(c->start+used+n-c->end>=capacity)return false;
    memmove(line+c->start+used,line+c->end,n-c->end+1);memcpy(line+c->start,encoded,used);*cursor=c->start+used;return true;
}
