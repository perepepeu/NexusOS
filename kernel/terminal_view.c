#include <terminal_view.h>
#include <utf8.h>
#include <runtime.h>
#include <stdbool.h>
#include <grapheme.h>
struct buffer { char *text; size_t size,used; bool failed; };
static void append(struct buffer *b,const char *text,size_t bytes) {
    if(b->failed || bytes>=b->size-b->used) { b->failed=true; return; }
    for(size_t i=0;i<bytes;++i) b->text[b->used++]=text[i];
}
static void span(struct buffer *b,const char *text,size_t start,size_t end) {
    while(start<end) {
        uint32_t c=0xfffd; size_t n=utf8_decode(text+start,end-start,&c); if(!n) n=1;
        if(c<32 || c==127) c='?';
        char encoded[4]; size_t bytes=utf8_encode(c,encoded); append(b,encoded,bytes); start+=n;
    }
}
static size_t advance(const char *text,size_t bytes,size_t at,size_t columns) {
    while(columns-- && at<bytes) at=grapheme_next(text,bytes,at);
    return at;
}
size_t terminal_prompt_format(const char *cwd,size_t columns,char *out,size_t capacity) {
    if(!capacity || !out) return 0;
    out[0]=0; if(!cwd) cwd="?";
    struct buffer b={out,capacity,0,false}; size_t limit=columns/2;
    if(limit<9) { if(limit>=2) append(&b,"> ",2); else if(limit) append(&b,">",1); }
    else {
        append(&b,"nexus:",6); size_t path_limit=limit-8,bytes=strlen(cwd),length=grapheme_columns(cwd,bytes);
        if(length<=path_limit) span(&b,cwd,0,bytes);
        else if(path_limit>=6) {
            size_t root_end=1;
            while(root_end<bytes && cwd[root_end]!='/') root_end=utf8_next(cwd,bytes,root_end);
            size_t root_width=grapheme_columns(cwd,root_end),room=path_limit-5,start=0;
            if(root_end<bytes && root_width+6<=path_limit) { span(&b,cwd,0,root_end); room-=root_width; }
            append(&b,"/.../",5);
            /* Preserve as many complete trailing components as will fit. */
            for(size_t i=0;i<bytes;++i) if(cwd[i]=='/' && i+1<bytes) {
                start=i+1; if(grapheme_columns(cwd+start,bytes-start)<=room) break;
            }
            size_t tail=grapheme_columns(cwd+start,bytes-start);
            if(tail<=room) span(&b,cwd,start,bytes);
            else {
                size_t front=(room-1)/2,back=room-1-front;
                span(&b,cwd,start,advance(cwd,bytes,start,front)); append(&b,"\xe2\x80\xa6",3);
                span(&b,cwd,advance(cwd,bytes,start,tail-back),bytes);
            }
        } else {
            append(&b,"\xe2\x80\xa6",3);
            span(&b,cwd,advance(cwd,bytes,0,length-(path_limit-1)),bytes);
        }
        append(&b,"> ",2);
    }
    if(b.failed) { out[0]=0; return 0; }
    out[b.used]=0; return b.used;
}
struct terminal_window terminal_line_window(const char *line,size_t cursor,size_t columns,size_t prefix) {
    size_t bytes=strlen(line); if(cursor>bytes) cursor=bytes;
    size_t caret=grapheme_columns(line,cursor),available=columns>prefix ? columns-prefix-1:0;
    size_t offset=available && caret>=available ? caret-available+1:0;
    size_t start=advance(line,bytes,0,offset),end=advance(line,bytes,start,available);
    return (struct terminal_window){start,end,prefix+(available ? caret-offset:0)};
}
