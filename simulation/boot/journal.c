/* Host fault injection through the real page-splitting EEPROM BSP. */
#include "boot.h"
#include "device_port.h"
#include "bsp_eeprom_conf.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static uint8_t media[EE_BYTES];
static uint32_t versions[2][2]={{10,20},{10,20}};
static int budget=-1;
static bool offline;
static unsigned writes;

uint32_t image_release(unsigned core, unsigned slot)
{
    assert(slot<2 && (core==4 || core==7));
    return versions[core==4][slot];
}

DeviceStatus port_ee_access(uint8_t addr,uint8_t off,const uint8_t *tx,uint8_t *rx,uint16_t size)
{
    assert(addr==EE_BASE && (unsigned)off+size<=128);
    if (offline) return DEV_IO;
    if (!tx) {
        memcpy(rx,media+off,size);
        return DEV_OK;
    }
    assert(off/EE_PAGE==(off+size-1)/EE_PAGE);
    for (unsigned i=0;i<size;i++) {
        if (budget==0) return DEV_IO;
        if (budget>0) --budget;
        media[off+i]=tx[i];
        writes++;
    }
    return DEV_OK;
}
DeviceStatus port_ee_ready(uint8_t addr) { assert(addr==EE_BASE); return DEV_OK; }
void port_wait_ms(uint32_t ms) { (void)ms; }

static Selection select_slot(unsigned slot,unsigned trial)
{
    Selection s;
    assert(boot_select(&s));
    assert(s.slot==slot && s.trial==trial && s.release==versions[0][slot]);
    return s;
}

static void cuts(const Selection *s, unsigned stage)
{
    uint8_t snapshot[128];
    memcpy(snapshot,media,sizeof snapshot);
    for (budget=0;budget<56;) {
        int cut=budget;
        Selection candidate;
        memcpy(media,snapshot,sizeof snapshot);
        if (stage==0) assert(!boot_request(s,SLOT_B,BOOT_TRIES));
        if (stage==1) assert(!boot_select(&candidate));
        if (stage==2) assert(!boot_confirm(s));
        if (stage==3) assert(!boot_select(&candidate));
        budget=-1;
        if (stage==0 || stage==3) select_slot(SLOT_A,0);
        else select_slot(SLOT_B,1);
        budget=cut+1;
    }
    budget=-1;
    memcpy(media,snapshot,sizeof snapshot);
}

int main(void)
{
    assert(boot_crc("123456789",9,UINT32_MAX)==0xcbf43926);
    memset(media,0xff,sizeof media);
    Selection a=select_slot(SLOT_A,0),tmp;
    assert(a.sequence==1 && writes==56);
    select_slot(SLOT_A,0);
    assert(writes==56);
    offline=true;
    assert(!boot_select(&tmp));
    offline=false;
    assert(!boot_request(&a,SLOT_A,1) && !boot_request(&a,SLOT_B,0) &&
           !boot_request(&a,SLOT_B,4) && !boot_request(&a,NO_SLOT,1));
    versions[1][1]=21;
    assert(!boot_request(&a,SLOT_B,3));
    versions[1][1]=20;
    cuts(&a,0);
    assert(boot_request(&a,SLOT_B,BOOT_TRIES));
    cuts(&a,1);
    Selection b=select_slot(SLOT_B,1);
    cuts(&b,2);
    select_slot(SLOT_B,1);
    assert(!boot_confirm(&b));
    select_slot(SLOT_B,1);
    cuts(&b,3);
    a=select_slot(SLOT_A,0);
    assert(boot_request(&a,SLOT_B,BOOT_TRIES));
    versions[0][1]=versions[1][1]=22;
    a=select_slot(SLOT_A,0); /* Replaced after the request. */
    assert(boot_request(&a,SLOT_B,BOOT_TRIES));
    b=select_slot(SLOT_B,1);
    assert(boot_confirm(&b) && !boot_confirm(&b));
    select_slot(SLOT_B,0);
    memset(media,0,128);
    a=select_slot(SLOT_A,0);
    assert(boot_request(&a,SLOT_B,1));
    media[64+12]^=1;
    select_slot(SLOT_A,0);
    media[0]^=1;
    assert(!boot_select(&tmp));
    memset(media,0xff,128);
    a=select_slot(SLOT_A,0);
    BootRecord record;
    memcpy(&record,media,sizeof record);
    record.sequence=UINT32_MAX;
    record.crc=boot_crc(&record,offsetof(BootRecord,crc),UINT32_MAX);
    memcpy(media,&record,sizeof record);
    a=select_slot(SLOT_A,0);
    assert(boot_request(&a,SLOT_B,1));
    assert(select_slot(SLOT_B,1).sequence==1);
    puts("PASS 224 torn writes, page bounds, stale confirmation, version mismatch, corruption, wrap");
}
