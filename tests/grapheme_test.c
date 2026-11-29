#include <grapheme.h>
#include <utf8.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
    FILE *f=fopen("unicode/17.0.0/GraphemeBreakTest.txt","r");assert(f);char row[8192];unsigned int cases=0;
    while(fgets(row,sizeof row,f)) {
        char *comment=strchr(row,'#');if(comment)*comment=0;
        char text[1024];size_t bytes=0,expected[256],count=0;
        for(char *token=strtok(row," \t\r\n");token;token=strtok(0," \t\r\n")) {
            if(!strcmp(token,"÷")) expected[count++]=bytes;
            else if(strcmp(token,"×")) bytes+=utf8_encode((uint32_t)strtoul(token,0,16),text+bytes);
        }
        if(!count) continue;
        assert(expected[0]==0 && expected[count-1]==bytes);
        size_t at=0;
        for(size_t i=1;i<count;++i) { at=grapheme_next(text,bytes,at); if(at!=expected[i]) { fprintf(stderr,"case %u offset %zu expected %zu\n",cases,at,expected[i]);abort(); } }
        for(size_t i=count-1;i>0;--i) assert(grapheme_prev(text,expected[i])==expected[i-1]);
        assert(grapheme_columns(text,bytes)==count-1);++cases;
    }
    fclose(f);assert(cases==766);
    assert(unicode_compose('e',0x301)==0xe9 && unicode_compose(0x1100,0x1161)==0xac00 && unicode_compose(0xac00,0x11a8)==0xac01);
    assert(unicode_mark(0x1e8d0) && unicode_mark(0x301) && !unicode_mark('a'));
    printf("OK: Unicode 17, %u official grapheme cases, reverse navigation and composition.\n",cases);
}
