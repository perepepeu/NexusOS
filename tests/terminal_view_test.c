#include <terminal_view.h>
#include <utf8.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    char out[300];
    assert(terminal_prompt_format("/",80,out,sizeof out) && !strcmp(out,"nexus:/> "));
    assert(terminal_prompt_format("/mnt/docs",80,out,sizeof out) && !strcmp(out,"nexus:/mnt/docs> "));
    const char *path="/tmp/um/diretorio/muito/profundo/acao";
    assert(terminal_prompt_format(path,64,out,sizeof out) && strstr(out,"/tmp/.../profundo/acao> ") && utf8_columns(out,strlen(out))<=32);
    const char *unicode="/tmp/um/diretorio/muito/profundo/a\xc3\xa7\xc3\xa3o";
    assert(terminal_prompt_format(unicode,64,out,sizeof out) && strstr(out,"profundo/a\xc3\xa7\xc3\xa3o> "));
    assert(terminal_prompt_format("/tmp/abcdefghijklmnopqrstuvwxyz12345",60,out,sizeof out) && strstr(out,"\xe2\x80\xa6") && utf8_columns(out,strlen(out))<=30);
    for(size_t columns=1;columns<150;++columns) {
        assert(terminal_prompt_format(unicode,columns,out,sizeof out) || columns==1);
        assert(utf8_columns(out,strlen(out))<=columns/2);
        size_t at=0; while(at<strlen(out)) { uint32_t c; size_t n=utf8_decode(out+at,strlen(out)-at,&c); assert(n && c!=0xfffd); at+=n; }
    }
    unsigned char guard[10]; memset(guard,0xa5,sizeof guard);
    assert(!terminal_prompt_format(path,80,(char *)guard+1,8) && guard[1]==0 && guard[0]==0xa5 && guard[9]==0xa5);
    const char *line="a\xc3\xa7\xe2\x82\xac" "bcdefghijklmnopqrstuvwxyz";
    struct terminal_window view=terminal_line_window(line,6,12,5);
    assert(view.start==0 && view.caret_column==8 && utf8_columns(line+view.start,view.end-view.start)==6);
    view=terminal_line_window(line,strlen(line),12,5);
    assert(view.caret_column==10 && view.end==strlen(line) && utf8_columns(line+view.start,view.end-view.start)==5);
    view=terminal_line_window(line,0,12,5); assert(view.start==0 && view.caret_column==5);
    view=terminal_line_window(line,999,1,1); assert(view.start==view.end && view.caret_column==1);
    puts("OK: prompt abreviado, componentes/UTF-8, limites e viewport sem cortar caracteres.");
}
