#include <settings.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    struct terminal_settings s,out;settings_defaults(&s);s.layout=KEYBOARD_ABNT2;s.locale=LOCALE_EN_US;s.generation=UINT64_MAX;
    strcpy(s.font_path,"@/NEXUS0.PSF");char text[2048];size_t n=settings_encode(&s,text,sizeof text);assert(n);
    assert(settings_decode(&out,text,n) && out.layout==s.layout && out.locale==s.locale && out.generation==s.generation && !strcmp(out.font_path,s.font_path));
    for(size_t i=0;i<n;++i) {text[i]^=1;assert(!settings_decode(&out,text,n));text[i]^=1;}
    assert(!settings_decode(&out,text,n-1));s.style.foreground=s.style.background;assert(!settings_encode(&s,text,sizeof text));
    puts("OK: settings schema, checksum, locale/layout/style, truncation and torn-byte rejection.");
}
