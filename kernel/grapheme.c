#include <grapheme.h>
#include <utf8.h>
enum { OTHER,CR,LF,CONTROL,EXTEND,ZWJ,RI,PREPEND,SPACINGMARK,L,V,T,LV,LVT };
struct unicode_range { uint32_t low,high; unsigned int value; };
struct unicode_pair { uint64_t key; uint32_t result; };
#include <unicode.inc>
#define LOOKUP(table,c) lookup(table,sizeof table/sizeof *table,c)
static unsigned int lookup(const struct unicode_range *ranges,size_t count,uint32_t c) {
    size_t lo=0,hi=count;
    while(lo<hi) { size_t mid=lo+(hi-lo)/2; if(ranges[mid].high<c) lo=mid+1; else hi=mid; }
    return lo<count && ranges[lo].low<=c ? ranges[lo].value:0;
}
bool unicode_mark(uint32_t c) { return LOOKUP(mark_ranges,c)!=0; }
unsigned int unicode_combining_class(uint32_t c) { return LOOKUP(combining_ranges,c); }
uint32_t unicode_compose(uint32_t a,uint32_t b) {
    if(a>=0x1100 && a<0x1113 && b>=0x1161 && b<0x1176) return 0xac00+((a-0x1100)*21+b-0x1161)*28;
    if(a>=0xac00 && a<=0xd7a3 && (a-0xac00)%28==0 && b>0x11a7 && b<0x11c3) return a+b-0x11a7;
    uint64_t key=((uint64_t)a<<21)|b; size_t lo=0,hi=sizeof composition_pairs/sizeof *composition_pairs;
    while(lo<hi) { size_t mid=lo+(hi-lo)/2; if(composition_pairs[mid].key<key) lo=mid+1; else hi=mid; }
    return lo<sizeof composition_pairs/sizeof *composition_pairs && composition_pairs[lo].key==key ? composition_pairs[lo].result:0;
}
bool grapheme_feed(struct grapheme_state *s,uint32_t c) {
    unsigned int next=LOOKUP(grapheme_ranges,c),previous=s->previous,indic=LOOKUP(indic_ranges,c);
    bool picture=LOOKUP(pictographic_ranges,c),boundary=true;
    if(!s->started) boundary=true;
    else if(previous==CR && next==LF) boundary=false;
    else if(previous==CR || previous==LF || previous==CONTROL || next==CR || next==LF || next==CONTROL) boundary=true;
    else if(previous==L && (next==L || next==V || next==LV || next==LVT)) boundary=false;
    else if((previous==LV || previous==V) && (next==V || next==T)) boundary=false;
    else if((previous==LVT || previous==T) && next==T) boundary=false;
    else if(next==EXTEND || next==ZWJ || next==SPACINGMARK || previous==PREPEND) boundary=false;
    else if(indic==1 && s->indic==2) boundary=false;
    else if(picture && previous==ZWJ && s->zwj_pictographic) boundary=false;
    else if(previous==RI && next==RI && s->regional%2) boundary=false;
    s->started=true; s->previous=next;
    s->regional=next==RI ? (previous==RI ? s->regional+1:1):0;
    if(picture) { s->pictographic_extend=true; s->zwj_pictographic=false; }
    else if(next==ZWJ) { s->zwj_pictographic=s->pictographic_extend; s->pictographic_extend=false; }
    else if(next!=EXTEND) { s->pictographic_extend=false; s->zwj_pictographic=false; }
    else s->zwj_pictographic=false;
    if(indic==1) s->indic=1;
    else if(indic==2 && s->indic) s->indic=2;
    else if(indic!=3) s->indic=0;
    return boundary;
}
size_t grapheme_next(const char *text,size_t bytes,size_t index) {
    if(index>=bytes) return bytes;
    struct grapheme_state state={0}; size_t at=index;
    while(at<bytes) {
        uint32_t c=0xfffd; size_t n=utf8_decode(text+at,bytes-at,&c); if(!n) n=1;
        if(grapheme_feed(&state,c) && at!=index) break;
        at+=n;
    }
    return at;
}
size_t grapheme_prev(const char *text,size_t index) {
    size_t at=0,previous=0;
    while(at<index) { previous=at; at=grapheme_next(text,index,at); }
    return previous;
}
size_t grapheme_columns(const char *text,size_t bytes) {
    size_t count=0;
    for(size_t at=0;at<bytes;at=grapheme_next(text,bytes,at)) ++count;
    return count;
}
