#include <utf8.h>
size_t utf8_encode(uint32_t c,char out[4]) {
    if(c>0x10ffff || (c>=0xd800 && c<=0xdfff)) return 0;
    if(c<0x80) { out[0]=(char)c; return 1; }
    if(c<0x800) { out[0]=(char)(0xc0|(c>>6)); out[1]=(char)(0x80|(c&63)); return 2; }
    if(c<0x10000) { out[0]=(char)(0xe0|(c>>12)); out[1]=(char)(0x80|((c>>6)&63)); out[2]=(char)(0x80|(c&63)); return 3; }
    out[0]=(char)(0xf0|(c>>18)); out[1]=(char)(0x80|((c>>12)&63)); out[2]=(char)(0x80|((c>>6)&63)); out[3]=(char)(0x80|(c&63)); return 4;
}
size_t utf8_decode(const char *text,size_t bytes,uint32_t *out) {
    if(!bytes) return 0;
    const unsigned char *p=(const unsigned char *)text; unsigned int n; uint32_t c;
    if(p[0]<0x80) { *out=p[0]; return 1; }
    if(p[0]>=0xc2 && p[0]<=0xdf) { n=2; c=p[0]&31; }
    else if(p[0]>=0xe0 && p[0]<=0xef) { n=3; c=p[0]&15; }
    else if(p[0]>=0xf0 && p[0]<=0xf4) { n=4; c=p[0]&7; }
    else goto invalid;
    for(unsigned int i=1;i<n;++i) {
        if(i>=bytes) return 0;
        if(p[i]<0x80 || p[i]>0xbf) goto invalid;
        if(i==1 && ((p[0]==0xe0 && p[i]<0xa0) || (p[0]==0xed && p[i]>=0xa0) ||
            (p[0]==0xf0 && p[i]<0x90) || (p[0]==0xf4 && p[i]>=0x90))) goto invalid;
        c=(c<<6)|(p[i]&63);
    }
    *out=c; return n;
invalid:
    *out=0xfffd; return 1;
}
size_t utf8_next(const char *text,size_t bytes,size_t index) {
    if(index>=bytes) return bytes;
    uint32_t c; size_t n=utf8_decode(text+index,bytes-index,&c); return index+(n ? n:1);
}
size_t utf8_prev(const char *text,size_t index) {
    if(!index) return 0;
    --index; unsigned int limit=3;
    while(index && limit-- && ((unsigned char)text[index]&0xc0)==0x80) --index;
    return index;
}
size_t utf8_columns(const char *text,size_t bytes) {
    size_t columns=0;
    for(size_t at=0;at<bytes;at=utf8_next(text,bytes,at)) ++columns;
    return columns;
}
