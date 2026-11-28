#include <table.h>
#include <utf8.h>
#include <runtime.h>
#include <grapheme.h>
void text_u64(char out[21],uint64_t value) {
    char reverse[20]; size_t n=0;
    do { reverse[n++]=(char)('0'+value%10); value/=10; } while(value);
    for(size_t i=0;i<n;++i) out[i]=reverse[n-i-1];
    out[n]=0;
}
void text_i64(char out[21],int64_t value) {
    if(value>=0) text_u64(out,(uint64_t)value);
    else {
        char magnitude[21]; text_u64(magnitude,0-(uint64_t)value); out[0]='-';
        size_t i=0; do { out[i+1]=magnitude[i]; } while(magnitude[i++]);
    }
}
void text_hex(char out[19],uint64_t value) {
    static const char digits[]="0123456789abcdef"; char reverse[16]; size_t n=0;
    do { reverse[n++]=digits[value&15]; value>>=4; } while(value);
    out[0]='0'; out[1]='x'; for(size_t i=0;i<n;++i) out[i+2]=reverse[n-i-1]; out[n+2]=0;
}
void table_init(struct text_table *t,const struct table_column *columns,size_t count) {
    *t=(struct text_table){0}; if(count>TABLE_COLUMNS || !columns) return;
    t->count=count;
    for(size_t i=0;i<count;++i) {
        t->columns[i]=columns[i]; if(!t->columns[i].heading) t->columns[i].heading="";
        size_t width=grapheme_columns(t->columns[i].heading,strlen(t->columns[i].heading));
        if(t->columns[i].width<width) t->columns[i].width=width;
    }
}
void table_measure(struct text_table *t,size_t col,const char *value) {
    if(col>=t->count || !value) return;
    size_t n=grapheme_columns(value,strlen(value)); if(t->columns[col].width<n) t->columns[col].width=n;
}
void table_fit(struct text_table *t,size_t columns,size_t flexible) {
    if(!t->count || flexible>=t->count) return;
    size_t occupied=t->count-1;
    for(size_t i=0;i<t->count;++i) if(i!=flexible) {
        if(t->columns[i].width>SIZE_MAX-occupied) return;
        occupied+=t->columns[i].width;
    }
    size_t minimum=grapheme_columns(t->columns[flexible].heading,strlen(t->columns[flexible].heading));
    size_t room=columns>occupied ? columns-occupied:minimum;
    if(room<minimum) room=minimum;
    if(t->columns[flexible].width>room) t->columns[flexible].width=room;
}
static bool append(char *out,size_t capacity,size_t *used,const char *text,size_t bytes) {
    if(bytes>=capacity-*used) return false;
    for(size_t i=0;i<bytes;++i) out[(*used)++]=text[i];
    return true;
}
size_t table_format(const struct text_table *t,const char *const *cells,char *out,size_t capacity) {
    if(!out || !capacity) return 0;
    out[0]=0; if(!t || !cells || !t->count || t->count>TABLE_COLUMNS) return 0;
    size_t used=0;
    for(size_t col=0;col<t->count;++col) {
        const char *value=cells[col] ? cells[col]:""; size_t bytes=strlen(value),length=grapheme_columns(value,bytes),width=t->columns[col].width;
        bool clipped=length>width;
        size_t visible=clipped ? width:length,padding=width-visible;
        if(t->columns[col].right) for(size_t i=0;i<padding;++i) if(!append(out,capacity,&used," ",1)) goto fail;
        size_t at=0;
        for(size_t i=0;i<visible;++i) {
            if(clipped && i+1==visible) { if(!append(out,capacity,&used,"\xe2\x80\xa6",3)) goto fail; }
            else {
                size_t end=grapheme_next(value,bytes,at);
                while(at<end) {
                    uint32_t c=0xfffd; size_t n=utf8_decode(value+at,end-at,&c); if(!n) n=1;
                    if(c<32 || c==127) c='?';
                    char encoded[4]; size_t count=utf8_encode(c,encoded);
                    if(!append(out,capacity,&used,encoded,count)) goto fail;
                    at+=n;
                }
            }
        }
        if(!t->columns[col].right && col+1<t->count) for(size_t i=0;i<padding;++i) if(!append(out,capacity,&used," ",1)) goto fail;
        if(col+1<t->count && !append(out,capacity,&used," ",1)) goto fail;
    }
    if(!append(out,capacity,&used,"\n",1)) goto fail;
    out[used]=0; return used;
fail:
    out[0]=0; return 0;
}
