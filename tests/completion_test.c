#include <completion.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    struct completion c;char line[128]="he";size_t cursor=2;
    assert(completion_begin(&c,line,cursor) && !c.argument);
    completion_add(&c,"help");completion_add(&c,"heap");completion_add(&c,"version");
    assert(c.matches==2 && !strcmp(c.common,"he"));
    strcpy(line,"vers");cursor=4;assert(completion_begin(&c,line,cursor));completion_add(&c,"version");
    assert(completion_apply(&c,line,sizeof line,&cursor) && !strcmp(line,"version ") && cursor==8);
    strcpy(line,"cat '/tmp/minha n");cursor=strlen(line);assert(completion_begin(&c,line,cursor) && c.argument==1);
    completion_add(&c,"/tmp/minha nota");assert(completion_apply(&c,line,sizeof line,&cursor));assert(!strcmp(line,"cat /tmp/minha\\ nota "));
    strcpy(line,"cp '/tmp/abZZ' /tmp/dest");cursor=11;assert(completion_begin(&c,line,cursor));completion_add(&c,"/tmp/abcdef");
    assert(completion_apply(&c,line,sizeof line,&cursor) && !strcmp(line,"cp /tmp/abcdef /tmp/dest"));
    strcpy(line,"cat /t");cursor=6;assert(completion_begin(&c,line,cursor));completion_add(&c,"/tmp/");
    assert(completion_apply(&c,line,sizeof line,&cursor) && !strcmp(line,"cat /tmp/"));
    strcpy(line,"cat ");cursor=4;assert(completion_begin(&c,line,cursor));
    completion_add(&c,"é");completion_add(&c,"ê");assert(!*c.common);
    for(unsigned int i=0;i<1000;++i)completion_add(&c,"x");
    assert(c.listed==COMPLETION_LIST && c.matches==1002);
    strcpy(line,"cat /t");cursor=6;assert(completion_begin(&c,line,cursor));completion_add(&c,"/tmp/too-long");
    assert(!completion_apply(&c,line,8,&cursor) && !strcmp(line,"cat /t"));
    strcpy(line,"cat one\\ two");cursor=strlen(line);assert(completion_begin(&c,line,cursor) && !strcmp(c.prefix,"one two"));
    strcpy(line,"cat \"a\\zb");cursor=strlen(line);assert(completion_begin(&c,line,cursor) && !strcmp(c.prefix,"a\\zb"));
    puts("OK: completion: caret, quotes, escapes, paths, common UTF-8 prefix, capacity and bounded listing.");
}
