#include <shell.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void) {
    char line[SHELL_LINE]="write '/tmp/minha nota' \"ação e café\""; struct shell_words w;
    assert(shell_parse(line,&w)==SHELL_PARSE_OK && w.argc==3 && !strcmp(w.argv[1],"/tmp/minha nota") && !strcmp(w.argv[2],"ação e café"));
    char escape[]="echo a\\ b '' \"x\\\"y\""; assert(!shell_parse(escape,&w) && w.argc==4 && !strcmp(w.argv[1],"a b") && !*w.argv[2] && !strcmp(w.argv[3],"x\"y"));
    char bad[]="rm \"unfinished";assert(shell_parse(bad,&w)==SHELL_PARSE_QUOTES && !w.argc);
    char backslash[]="echo \"a\\zb\"";assert(!shell_parse(backslash,&w) && !strcmp(w.argv[1],"a\\zb"));
    char help[]="rm --help /tmp/x"; assert(!shell_parse(help,&w) && shell_help_requested(&w));
    char literal[]="echo -- --help"; assert(!shell_parse(literal,&w) && !shell_help_requested(&w) && w.argc==2 && !strcmp(w.argv[1],"--help"));
    char quoted[]="echo '--help'"; assert(!shell_parse(quoted,&w) && !shell_help_requested(&w));
    assert(shell_find("PS") && !shell_find("absent") && shell_count()>50);
    for(size_t i=0;i<shell_count();++i) {
        const struct shell_command *c=shell_get(i);assert(c->min<=c->max && c->max<SHELL_ARGC && shell_find(c->name)==c);
        assert(*msg_locale(c->description,LOCALE_PT_BR) && *msg_locale(c->description,LOCALE_EN_US));
    }
    assert(i18n_set("en-US") && !strcmp(msg(M_LOCALE_CURRENT),"Language: "));
    assert(!i18n_set("invalid") && i18n_locale()==LOCALE_EN_US && i18n_set("pt-BR"));
    assert(!strcmp(msg(M_TEST_FALLBACK),"English fallback"));
    puts("OK: registry, localized help metadata, fallback, quoting, escaping and --help.");
}
