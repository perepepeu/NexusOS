#include <platform/firmware.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t bytes[0x8000];
static uint64_t denied;
static void put(uint64_t address,uint64_t value,unsigned int size) { for(unsigned int i=0;i<size;++i)bytes[address+i]=(uint8_t)(value>>(8*i)); }
static void seal(uint64_t address,size_t size,unsigned int offset) {
    bytes[address+offset]=0;uint8_t sum=0;for(size_t i=0;i<size;++i)sum+=bytes[address+i];bytes[address+offset]=(uint8_t)-sum;
}
static const uint8_t *map(void *context,uint64_t address,size_t size) {
    assert(context==bytes);if(address==denied || address>=sizeof bytes || size>sizeof bytes-address)return NULL;return bytes+address;
}
static void table(uint64_t address,const char *signature,uint32_t size) { memcpy(bytes+address,signature,4);put(address+4,size,4); }
static void fixture(bool extended) {
    memset(bytes,0,sizeof bytes);denied=0;
    memcpy(bytes+0x1000,"RSD PTR ",8);bytes[0x100f]=extended ? 2:0;put(0x1010,0x2000,4);
    table(0x2000,"RSDT",40);put(0x2024,0x3000,4);seal(0x2000,40,9);
    table(0x2800,"XSDT",44);put(0x2824,0x3000,8);seal(0x2800,44,9);
    if(extended) { put(0x1014,36,4);put(0x1018,0x2800,8); }
    seal(0x1000,20,8);if(extended)seal(0x1000,36,32);
    table(0x3000,"FACP",196);put(0x3028,0x4000,4);put(0x3040,0x604,4);bytes[0x3059]=2;
    put(0x3070,1u<<10,4);bytes[0x3074]=1;bytes[0x3075]=8;bytes[0x3077]=1;put(0x3078,0xcf9,8);bytes[0x3080]=6;
    seal(0x3000,196,9);
    const uint8_t aml[]={8,'_','S','5','_',0x12,6,2,0x0a,5,0x0a,6};
    table(0x4000,"DSDT",36+sizeof aml);memcpy(bytes+0x4024,aml,sizeof aml);seal(0x4000,36+sizeof aml,9);
}
int main(void) {
    struct platform_firmware_reader reader={map,bytes,0x1000};struct platform_acpi_power power;
    for(unsigned int extended=0;extended<2;++extended) {
        fixture(extended);assert(platform_acpi_discover(&reader,&power));
        assert(power.reset_port==0xcf9 && power.reset_value==6 && power.pm1a==0x604 && power.sleep_supported && power.sleep_a==5 && power.sleep_b==6);
        bytes[0x1008]^=1;assert(!platform_acpi_discover(&reader,&power));
    }
    fixture(true);denied=0x2800;assert(platform_acpi_discover(&reader,&power) && power.sleep_supported); /* RSDT fallback. */
    fixture(true);denied=0x4000;assert(platform_acpi_discover(&reader,&power) && !power.sleep_supported && power.reset_port==0xcf9);
    fixture(true);put(0x3070,(1u<<10)|(1u<<20),4);seal(0x3000,196,9);
    assert(!platform_acpi_discover(&reader,&power) && !power.sleep_supported && power.reset_port==0xcf9);
    fixture(true);put(0x2804,UINT32_MAX,4);denied=0x2000;assert(!platform_acpi_discover(&reader,&power));
    fixture(true);put(0x1014,4097,4);seal(0x1000,20,8);seal(0x1000,36,32);assert(!platform_acpi_discover(&reader,&power));
    fixture(false);bytes[0x3074]=0;seal(0x3000,196,9);assert(platform_acpi_discover(&reader,&power) && !power.reset_port && power.sleep_supported);
    fixture(false);bytes[0x4009]^=1;assert(platform_acpi_discover(&reader,&power) && !power.sleep_supported);
    fixture(true);reader.rsdp=UINT64_MAX-3;assert(!platform_acpi_discover(&reader,&power));reader.rsdp=0x1000;
    assert(!platform_acpi_discover(NULL,&power) && !power.sleep_supported && !power.reset_port);
    assert(!platform_acpi_discover(&reader,NULL));
    puts("OK: ACPI PC, RSDP/RSDT/XSDT/FADT/DSDT, checksums, limites, S5 e fallbacks sem I/O.");
}
