#include <console.h>
#include <framebuffer.h>
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <font.h>
static unsigned int polls;
static void poll_input(void) { ++polls; }
static bool initialize(const struct boot_video *boot) {
    struct video_mode mode;
    bool valid=framebuffer_select(boot,56,64,&mode)==HAL_DEVICE_OK;
    return console_init(valid ? &mode:NULL);
}
int main(void) {
    const size_t width=97,height=91,pitch=width*4+28,bytes=pitch*height;
    unsigned char *memory=malloc(bytes+64); assert(memory);
    for(size_t i=0;i<bytes+64;++i) memory[i]=0xa5;
    struct boot_framebuffer fb={.address=memory+32,.width=width,.height=height,.pitch=pitch,.bpp=32,
        .memory_model=BOOT_FRAMEBUFFER_RGB,.red_mask_size=8,.red_mask_shift=16,
        .green_mask_size=8,.green_mask_shift=8,.blue_mask_size=8,.blue_mask_shift=0};
    struct boot_video response={.count=1,.items=&fb};
    assert(initialize(&response));
    struct console_info info;
    assert(console_info(&info) && info.width==width && info.height==height && info.pitch==pitch && info.bpp==32 && info.rs==16);
    fb.width=0;assert(console_info(&info) && info.width==width);fb.width=width; /* Console owns its mode. */
    struct boot_framebuffer choices[2]={fb,fb};choices[0].width=1;
    struct boot_video alternatives={.count=2,.items=choices};struct video_mode selected;
    assert(framebuffer_select(&alternatives,56,64,&selected)==HAL_DEVICE_OK && selected.surface.width==width);
    assert(framebuffer_driver_init(NULL,56,64,&selected)==HAL_DEVICE_NO_DEVICE);
    assert(framebuffer_driver_init(&alternatives,56,64,&selected)==HAL_DEVICE_OK);
    assert(!console_info(0));
    assert(console_columns()==(width-48)/8);
    assert(FONT_WIDTH==8 && FONT_HEIGHT==16 && font_glyph_count()==1356);
    for(unsigned int c='A';c<='Z';++c) assert(memcmp(font_bitmap(c),font_bitmap(c+32),FONT_HEIGHT));
    assert(memcmp(font_bitmap('c'),font_bitmap(0xe7),FONT_HEIGHT));
    assert(memcmp(font_bitmap(0xe7),font_bitmap(0xc7),FONT_HEIGHT));
    unsigned char *snapshot=malloc(bytes); assert(snapshot);
    console_write_n("\xc3",1); /* Prefix held across writes. */
    for(size_t y=0;y<height;++y) for(size_t x=0;x<width;++x)
        assert(*(uint32_t *)(memory+32+y*pitch+x*4)==0x101820);
    console_write_n("\xa7",1); memcpy(snapshot,memory+32,bytes);
    console_clear(); console_write("\xc3\xa7"); assert(!memcmp(snapshot,memory+32,bytes));
    console_clear(); console_write("c"); assert(memcmp(snapshot,memory+32,bytes));
    console_clear(); console_input("","\xc3\xa7" "a",2);
    assert(*(uint32_t *)(memory+32+38*pitch+32*4)==0xdcebf5); /* One 8x16 cell, not two UTF-8 bytes. */
    assert(*(uint32_t *)(memory+32+38*pitch+40*4)==0x101820);
    console_clear(); console_write_n("\xc3X",2); /* Malformed prefix does not swallow ASCII. */
    bool ink=false;
    for(size_t y=24;y<24+FONT_HEIGHT;++y) for(size_t x=24+FONT_WIDTH;x<24+2*FONT_WIDTH;++x)
        if(*(uint32_t *)(memory+32+y*pitch+x*4)!=0x101820) ink=true;
    assert(ink);
    console_clear();console_write("e\xcc\x81");memcpy(snapshot,memory+32,bytes);
    console_clear();console_write("\xc3\xa9");assert(!memcmp(snapshot,memory+32,bytes));
    console_set_graphics(true);console_write("GUI\n");assert(!memcmp(snapshot,memory+32,bytes));
    char deferred[512];assert(console_scrollback_copy(deferred,sizeof deferred)>0 && strstr(deferred,"GUI"));
    console_set_graphics(false);assert(memcmp(snapshot,memory+32,bytes));
    free(snapshot);
    for(unsigned int i=0;i<200;++i) { console_write("NexusOS: rolagem e limites\n"); console_input("nexus> ","abcdefghijklmnopqrstuv",UINT32_MAX); }
    console_input("nexus:/tmp/diretorio/profundo/mais/um/nivel> ","editar",3);
    console_set_input_poll(poll_input);polls=0;
    console_scrollback(1);assert(console_scrollback_offset()==1 && polls>1);
    char old[512];assert(console_scrollback_copy(old,sizeof old)>0);
    console_write("new\n");assert(console_scrollback_offset()>=1);console_scrollback_end();assert(!console_scrollback_offset());
    struct text_style changed={0xffeedd,0x203040,2,1,2};assert(console_configure(font_builtin(),&changed) && console_columns()==2);
    changed.foreground=changed.background;assert(!console_configure(font_builtin(),&changed));
    changed=(struct text_style){0xdcebf5,0x101820,1,0,0};assert(console_configure(font_builtin(),&changed));
    console_write_n("A\0B\r\b\n",6); console_clear();
    for(size_t i=0;i<32;++i) assert(memory[i]==0xa5 && memory[32+bytes+i]==0xa5);
    for(size_t y=0;y<height;++y) for(size_t x=width*4;x<pitch;++x) assert(memory[32+y*pitch+x]==0xa5);
    uint32_t *first=(void *)(memory+32); assert(*first==0x101820);
    fb.red_mask_shift=0; fb.blue_mask_shift=16; assert(initialize(&response)); assert(*first==0x201810);
    fb.blue_mask_shift=0; assert(!initialize(&response));
    console_write("sem framebuffer\n"); console_input("nexus> ","teste",0); console_clear();
    fb.blue_mask_shift=16; fb.pitch=width*4-1; assert(!initialize(&response));
    fb.pitch=pitch; fb.height=UINT64_MAX; assert(!initialize(&response));
    fb.height=height; fb.address=memory+33; assert(!initialize(&response) && !console_info(&info));
    fb.address=(void *)(uintptr_t)(UINTPTR_MAX-16); assert(!initialize(&response));
    assert(!console_init(0)); free(memory);
    assert(console_columns()==80);
    puts("OK: framebuffer, RGB/BGR, pitch com padding, rolagem, cursores, guardas e metadados invalidos.");
}
