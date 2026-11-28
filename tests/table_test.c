#include <table.h>
#include <utf8.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void) {
    char number[21]; text_u64(number,UINT64_MAX); assert(!strcmp(number,"18446744073709551615"));
    text_i64(number,INT64_MIN); assert(!strcmp(number,"-9223372036854775808"));
    text_i64(number,INT64_MAX); assert(!strcmp(number,"9223372036854775807"));
    text_i64(number,0); assert(!strcmp(number,"0")); char hex[19]; text_hex(hex,UINT64_MAX); assert(!strcmp(hex,"0xffffffffffffffff"));
    struct text_table t; const struct table_column cols[]={{"PID",3,true},{"ESTADO",10,false},{"NOME",8,false}};
    table_init(&t,cols,3); char row[80]; const char *cells[]={"12","READY","a\xc3\xa7\xc3\xa3o"};
    assert(table_format(&t,cells,row,sizeof row) && !strcmp(row," 12 READY      a\xc3\xa7\xc3\xa3o\n"));
    cells[0]="99999"; table_measure(&t,0,cells[0]); cells[2]="portugu\xc3\xaas-longo";
    assert(table_format(&t,cells,row,sizeof row) && !strcmp(row,"99999 READY      portugu\xe2\x80\xa6\n"));
    assert(utf8_columns(row,strlen(row))==5+1+10+1+8+1);
    table_fit(&t,22,2); assert(t.columns[2].width==5);
    assert(table_format(&t,cells,row,sizeof row) && !strcmp(row,"99999 READY      port\xe2\x80\xa6\n"));
    unsigned char guarded[8]; memset(guarded,0xa5,sizeof guarded);
    assert(!table_format(&t,cells,(char *)guarded+1,6) && guarded[1]==0 && guarded[0]==0xa5 && guarded[7]==0xa5);
    cells[2]="\xc3X"; assert(table_format(&t,cells,row,sizeof row) && strstr(row,"\xef\xbf\xbdX\n"));
    cells[2]="a\nb"; assert(table_format(&t,cells,row,sizeof row) && strstr(row,"a?b\n"));
    puts("OK: tabelas, colunas UTF-8, alinhamento, truncamento, capacidade e inteiros de 64 bits.");
}
