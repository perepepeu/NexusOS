#include <renderer.h>
#include <utf8.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void put32(unsigned char *p,uint32_t n) { for(unsigned int i=0;i<4;++i)p[i]=(unsigned char)(n>>(i*8)); }
int main(void) {
    unsigned char file[128]={0};put32(file,0x864ab572);put32(file+8,32);put32(file+12,1);put32(file+16,4);
    put32(file+20,8);put32(file+24,4);put32(file+28,9);
    for(unsigned int i=0;i<32;++i)file[32+i]=(unsigned char)(0x80>>(i%8));
    const unsigned char map[]={'A',0xff,'e',0xff,0xc3,0xa9,0xfe,'e',0xcc,0x81,0xff,0xcc,0x81,0xff};
    memcpy(file+64,map,sizeof map);size_t length=64+sizeof map;
    struct bitmap_font font;assert(psf2_open(&font,file,length)==FONT_OK && font.width==9 && font.height==4 && font.alias_count==4);
    struct font_alias index[4];assert(psf2_index(&font,index,4)==FONT_OK && font_get(&font,0xe9).present && !font_get(&font,'z').present);
    assert(font_sequence(&font,"e\xcc\x81",3).bytes==font_get(&font,0xe9).bytes);
    assert(psf2_open(&font,file,length-1)!=FONT_OK);assert(psf2_open(&font,file,20)==FONT_TRUNCATED);
    assert(psf2_open(&font,file,length)==FONT_OK);
    size_t width=41,height=25,pitch=width*4+12,bytes=pitch*height;
    unsigned char *memory=malloc(bytes+2),*copy=malloc(bytes);assert(memory && copy);memset(memory,0xa5,bytes+2);
    struct text_surface surface={memory+1,bytes,width,height,pitch,8,16,8,8,8,0};
    struct text_style style={0xdcebf5,0x101820,2,2,3};assert(renderer_surface_valid(&surface));
    renderer_fill(&surface,0,0,width,height,style.background);
    renderer_cluster(&surface,&font,&style,2,3,"e\xcc\x81",3);memcpy(copy,memory+1,bytes);
    renderer_fill(&surface,0,0,width,height,style.background);renderer_cluster(&surface,&font,&style,2,3,"\xc3\xa9",2);assert(!memcmp(copy,memory+1,bytes));
    renderer_fill(&surface,0,0,width,height,style.background);renderer_cluster(&surface,font_builtin(),&style,2,3,"e\xcc\x81",3);memcpy(copy,memory+1,bytes);
    renderer_fill(&surface,0,0,width,height,style.background);renderer_cluster(&surface,font_builtin(),&style,2,3,"\xc3\xa9",2);assert(!memcmp(copy,memory+1,bytes));
    /* A font with separate base/mark glyphs need not contain precomposed é. */
    struct bitmap_font separate;unsigned char original[32];memcpy(original,file+32,32);
    memset(file+32,0,32);file[32+8+6]=0x40;file[32+24]=0x80;
    /* Remove only é from the Unicode aliases, leaving e and the accent. */
    const unsigned char separate_map[]={'A',0xff,'e',0xff,'X',0xff,0xcc,0x81,0xff};
    memcpy(file+64,separate_map,sizeof separate_map);assert(psf2_open(&separate,file,64+sizeof separate_map)==FONT_OK);
    assert(!font_get(&separate,0xe9).present && font_get(&separate,'e').present && font_get(&separate,0x301).present);
    renderer_fill(&surface,0,0,width,height,style.background);renderer_cluster(&surface,&separate,&style,2,3,"e\xcc\x81",3);memcpy(copy,memory+1,bytes);
    /* Exact oracle: two 2x2 foreground squares, one for each glyph. A missing
     * character box or an accent without its base must fail this check. */
    const unsigned char foreground[]={0xf5,0xeb,0xdc,0},background[]={0x20,0x18,0x10,0};
    for(size_t y=0;y<11;++y)for(size_t x=0;x<20;++x){
        bool set=(y<2 && x<2) || (y>=6 && y<8 && x>=2 && x<4);
        assert(!memcmp(copy+(3+y)*pitch+(2+x)*4,set ? foreground:background,4));
    }
    renderer_fill(&surface,0,0,width,height,style.background);renderer_cluster(&surface,&separate,&style,2,3,"e",1);assert(memcmp(copy,memory+1,bytes));
    memcpy(file+32,original,32);memcpy(file+64,map,sizeof map);assert(psf2_open(&font,file,length)==FONT_OK);
    renderer_cluster(&surface,&font,&style,width-1,height-1,"e",1);renderer_cluster(&surface,&font,&style,SIZE_MAX,0,"e",1);
    renderer_fill(&surface,SIZE_MAX,SIZE_MAX,SIZE_MAX,SIZE_MAX,0);assert(memory[0]==0xa5 && memory[bytes+1]==0xa5);
    for(size_t y=0;y<height;++y)for(size_t x=width*4;x<pitch;++x)assert(memory[1+y*pitch+x]==0xa5);
    surface.rs=surface.bs;assert(!renderer_surface_valid(&surface));surface.rs=16;surface.bytes=bytes-1;assert(!renderer_surface_valid(&surface));
    /* Mutated headers/tables may only produce bounded validated font views. */
    uint32_t random=1234567;
    for(unsigned int i=0;i<3000;++i) { unsigned char bad[128];memcpy(bad,file,sizeof bad);random=random*1664525+1013904223;bad[random%length]^=(unsigned char)(1u<<(i%8));
        if(psf2_open(&font,bad,length)==FONT_OK) { assert(font.width<=32 && font.height<=64);(void)font_get(&font,random%0x110000); } }
    free(copy);free(memory);puts("OK: PSF2 hostile headers/Unicode/sequences, GUI surface, scaling, NFD composition and clipping.");
}
