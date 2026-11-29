#include <hal/time.h>
#include <platform/pci.h>
#include <i18n.h>
#include <ata.h>
#include <io.h>
#include <interrupts.h>
#include <process.h>
#include <log.h>
#include <runtime.h>
#include <console.h>
#include <table.h>

static struct ata_channel channels[4];
static struct ata_drive drives[BLOCK_MAX_DEVICES];
static unsigned int channel_count, drive_count;
static bool initialized, busy;
static hal_device_id controller,drive_devices[BLOCK_MAX_DEVICES];
static uint8_t read8(void *p,uint16_t port) { (void)p; return inb(port); }
static uint16_t read16(void *p,uint16_t port) { (void)p; return inw(port); }
static void write8(void *p,uint16_t port,uint8_t value) { (void)p; outb(port,value); }
static void write16(void *p,uint16_t port,uint16_t value) { (void)p; outw(port,value); }
static uint64_t ticks(void *p) { (void)p; return hal_time_ticks(); }
static void relax(void *p) { (void)p; hal_wait_interrupt(); }
static bool enabled(void) {
    return hal_interrupts_enabled();
}
/* Single CPU: IRQs keep the logical clock running while preemption protects the channel.
 * Never call this synchronous API from an IRQ handler or with IF cleared. */
static struct block_result operate(void *context,uint64_t lba,uint32_t count,void *buffer,unsigned int operation) {
    if(!enabled()) return (struct block_result){.error=BLOCK_CONTEXT};
    process_preempt_disable();
    if(busy) { process_preempt_enable(); return (struct block_result){.error=BLOCK_BUSY}; }
    busy=true;
    struct block_result r=operation==0 ? ata_read(context,lba,count,buffer)
        : operation==1 ? ata_write(context,lba,count,buffer) : ata_flush(context);
    struct ata_drive *drive=context;
    if(drive->channel->faulted)for(unsigned int i=0;i<drive_count;++i)if(drives[i].channel==drive->channel)
        (void)hal_device_set_state(drive_devices[i],HAL_DEVICE_FAILED,(enum hal_device_error)(i==(unsigned int)(drive-drives) ? r.error:BLOCK_OFFLINE));
    busy=false; process_preempt_enable(); return r;
}
static struct block_result read_blocks(void *p,uint64_t l,uint32_t n,void *b) { return operate(p,l,n,b,0); }
static struct block_result write_blocks(void *p,uint64_t l,uint32_t n,const void *b) { return operate(p,l,n,(void *)b,1); }
static struct block_result flush_blocks(void *p) { return operate(p,0,0,0,2); }
static void probe_channel(uint16_t command,uint16_t control) {
    for(unsigned int i=0;i<channel_count;++i) if(channels[i].command==command) return;
    if(channel_count==4) { log_warn("ata",msg(M_TEXT_IDE_CHANNEL_LIMIT_REACHED_F05DF6)); return; }
    struct ata_channel *c=&channels[channel_count++];
    *c=(struct ata_channel){.command=command,.control=control,.io={read8,read16,write8,write16,ticks,relax,0}};
    for(unsigned int slave=0;slave<2 && drive_count<BLOCK_MAX_DEVICES;++slave) {
        struct ata_drive *d=&drives[drive_count]; *d=(struct ata_drive){.channel=c,.slave=slave!=0};
        process_preempt_disable(); struct block_result r=ata_identify(d); process_preempt_enable();
        if(r.error!=BLOCK_OK) {
            if(r.error!=BLOCK_NO_DEVICE) log_warn("ata",msg(M_TEXT_CHANNEL_X_UNIT_U_S_STATUS_X_ERROR_X_ECF193),
                command,slave,block_error_name(r.error),r.status_reg,r.error_reg);
            continue;
        }
        struct block_device device={.name="ata0",.sectors=d->sectors,.sector_size=d->sector_size,
            .ops={read_blocks,write_blocks,flush_blocks},.context=d};
        device.name[3]='0'+drive_count; memcpy(device.model,d->model,sizeof device.model);
        hal_device_id tracked=hal_device_register(device.name,HAL_DEVICE_BLOCK,HAL_DEVICE_PCI);
        if(!tracked)continue;
        (void)hal_device_set_state(tracked,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK);
        if(block_register(&device)) {
            drive_devices[drive_count]=tracked;
            (void)hal_device_set_state(drive_devices[drive_count],HAL_DEVICE_READY,HAL_DEVICE_OK);
            log_info("ata",msg(M_TEXT_S_S_LLU_SECTORS_OF_U_BYTES_LBA_U_FLUSH_S_72A57F),device.name,device.model,
                (unsigned long long)d->sectors,d->sector_size,d->lba48 ? 48u:28u,(d->flush||d->flush_ext) ? "sim":"nao");
            ++drive_count;
        } else (void)hal_device_set_state(tracked,HAL_DEVICE_FAILED,block_count()==BLOCK_MAX_DEVICES ? HAL_DEVICE_NO_SPACE:HAL_DEVICE_BAD_DATA);
    }
}
static bool ide_function(const struct platform_pci_function *device,void *context) {
    (void)context;
    if(device->class_code!=1)return true;
    unsigned int b=device->bus,s=device->slot,f=device->function;
    unsigned int subclass=device->subclass,interface=device->interface;
    log_info("pci",msg(M_TEXT_STORAGE_U_U_U_ID_X_CLASS_01_X_618889),b,s,f,device->id,subclass);
    if(subclass!=1) { log_warn("ata",msg(M_TEXT_CONTROLLER_HAS_NO_ATA_PIO_INTERFACE_IGNO_A4A82B));return true; }
    if(platform_pci_enable_io(b,s,f)!=HAL_DEVICE_OK)return true;
    for(unsigned int n=0;n<2;++n) {
        uint16_t command=n ? 0x170:0x1f0,control=n ? 0x376:0x3f6;
        if(interface&(1u<<(n*2))) {
            uint32_t cb=platform_pci_read(b,s,f,16+n*8),ct=platform_pci_read(b,s,f,20+n*8);
            if(!(cb&1) || !(ct&1) || !(cb&~3u) || !(ct&~3u) || (cb&~3u)>0xfff8 || (ct&~3u)>0xfffc) {
                log_warn("ata",msg(M_TEXT_INVALID_NATIVE_IDE_BARS_OR_MMIO_CHANNEL__C5C639));continue;
            }
            command=cb&~3u;control=(ct&~3u)+2;
        }
        probe_channel(command,control);
    }
    return true;
}
enum hal_device_error storage_driver_init(void) {
    if(initialized) {
        struct hal_device_info info;
        return hal_device_info(controller,&info) ? info.error:HAL_DEVICE_NO_DEVICE;
    }
    controller=hal_device_register("storage",HAL_DEVICE_CONTROLLER,HAL_DEVICE_PCI);
    if(!controller)return HAL_DEVICE_NO_SPACE;
    initialized=true;
    (void)hal_device_set_state(controller,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK);
    enum hal_device_error error=platform_pci_enumerate(ide_function,NULL);
    if(error==HAL_DEVICE_OK && !drive_count)error=HAL_DEVICE_NO_DEVICE;
    (void)hal_device_set_state(controller,error==HAL_DEVICE_OK ? HAL_DEVICE_READY:error==HAL_DEVICE_NO_DEVICE ? HAL_DEVICE_UNAVAILABLE:HAL_DEVICE_FAILED,error);
    log_info("storage",msg(M_TEXT_U_BLOCK_DEVICE_S_AVAILABLE_46DB16),(unsigned int)block_count());
    return error;
}
void storage_init(void) { (void)storage_driver_init(); }
void storage_list(void) {
    if(!block_count()) log_info("storage",msg(M_TEXT_NO_ATA_PIO_DISKS_AHCI_NVME_AND_VIRTIO_AR_3DFBCF));
    if(!block_count()) return;
    const struct table_column columns[]={{msg(M_TEXT_DISK_D4DF36),5,false},{msg(M_TEXT_SECTORS_24D18C),12,true},{msg(M_TEXT_SECTOR_E19059),5,true},{"TOTAL(B)",12,true},{msg(M_TEXT_MODE_AB06B3),4,false},{msg(M_TEXT_MODEL_A80919),24,false}};
    struct text_table table; table_init(&table,columns,6);
    for(size_t i=0;i<block_count();++i) {
        const struct block_device *d=block_get(i); char value[21]; table_measure(&table,0,d->name);
        text_u64(value,d->sectors); table_measure(&table,1,value); text_u64(value,d->sector_size); table_measure(&table,2,value);
        text_u64(value,d->sectors*d->sector_size); table_measure(&table,3,value);
    }
    table_fit(&table,console_columns(),5); table_header(&table);
    for(size_t i=0;i<block_count();++i) {
        const struct block_device *d=block_get(i);
        char sectors[21],size[21],total[21]; text_u64(sectors,d->sectors); text_u64(size,d->sector_size); text_u64(total,d->sectors*d->sector_size);
        const char *cells[]={d->name,sectors,size,total,d->read_only ? "RO":"RW",d->model}; table_print(&table,cells);
    }
}
