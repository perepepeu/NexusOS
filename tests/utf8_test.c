#include <utf8.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    for(uint32_t c=0;c<=0x10ffff;++c) {
        char text[4]; size_t n=utf8_encode(c,text); uint32_t decoded=0;
        if(c>=0xd800 && c<=0xdfff) { assert(!n); continue; }
        assert(n && n<=4 && utf8_decode(text,n,&decoded)==n && c==decoded);
        for(size_t i=0;i<n;++i) assert(!utf8_decode(text,i,&decoded));
    }
    char text[4]; assert(!utf8_encode(0x110000,text));
    const char valid[]="a\xc3\xa7\xe2\x82\xac\xf0\x9f\x98\x80z";
    assert(utf8_columns(valid,strlen(valid))==5);
    size_t positions[]={0,1,3,6,10,11};
    for(unsigned int i=0;i<5;++i) { assert(utf8_next(valid,11,positions[i])==positions[i+1]); assert(utf8_prev(valid,positions[i+1])==positions[i]); }
    assert(!utf8_prev(valid,0) && utf8_next(valid,11,11)==11);
    const char *bad[]={"\x80","\xc0\xaf","\xc1\xbf","\xe0\x80\x80","\xed\xa0\x80","\xf0\x80\x80\x80","\xf4\x90\x80\x80","\xf5\x80\x80\x80","\xff","\xc3z"};
    for(unsigned int i=0;i<sizeof bad/sizeof *bad;++i) { uint32_t c; assert(utf8_decode(bad[i],strlen(bad[i]),&c)==1 && c==0xfffd); }
    puts("OK: UTF-8, todos os escalares Unicode, prefixes, limites, overlongs, surrogates e edicao por caractere.");
}
