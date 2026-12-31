#include "boot.h"
#include "bsp_eeprom.h"
#include "bsp_eeprom_conf.h"
#include <string.h>

enum { MAGIC=0x48374252, SEALED=0x434F4D54, MAX_TRIES=BOOT_TRIES };
_Static_assert(sizeof(BootRecord)==64 && offsetof(BootRecord,commit)==3*EE_PAGE,
               "EEPROM ABI");
typedef struct { BootRecord r; unsigned index; } Journal;

static uint32_t pair(unsigned slot)
{
    uint32_t release=image_release(7,slot);
    return release && release==image_release(4,slot) ? release : 0;
}

static uint32_t checksum(const BootRecord *r)
{
    return boot_crc(r,offsetof(BootRecord,crc),UINT32_MAX);
}

static bool valid(const BootRecord *r)
{
    if (r->commit!=SEALED || r->magic!=MAGIC || r->schema!=1 ||
        r->crc!=checksum(r) || r->confirmed>=NO_SLOT || !r->confirmed_id) return false;
    if (r->pending==NO_SLOT) return !r->pending_id && !r->attempts;
    return r->pending<NO_SLOT && r->pending!=r->confirmed &&
           r->pending_id && r->attempts<=MAX_TRIES;
}

static bool save(Journal *j)
{
    BootRecord *r=&j->r, check;
    r->sequence++;
    r->crc=checksum(r);
    r->commit=SEALED;
    unsigned next=j->index^1u;
    uint16_t addr=next*sizeof *r, mark=addr+offsetof(BootRecord,commit);
    uint32_t invalid=0;
    if (!valid(r) ||
        BSP_EEPROM_Write(mark,&invalid,sizeof invalid)!=DEV_OK ||
        BSP_EEPROM_Write(addr,r,offsetof(BootRecord,commit))!=DEV_OK ||
        BSP_EEPROM_Write(mark,&r->commit,sizeof r->commit)!=DEV_OK ||
        BSP_EEPROM_Read(addr,&check,sizeof check)!=DEV_OK ||
        memcmp(r,&check,offsetof(BootRecord,padding))) return false;
    j->index=next;
    return true;
}

static bool load(Journal *j, bool provision)
{
    BootRecord copies[2];
    if (BSP_EEPROM_Read(0,copies,sizeof copies)!=DEV_OK) return false;
    bool a=valid(copies), b=valid(copies+1);
    if (!a && !b) {
        const uint8_t *p=(const uint8_t *)copies;
        if (!provision || (p[0]!=0xff && p[0]!=0)) return false;
        for (unsigned i=1;i<sizeof copies;i++) if (p[i]!=p[0]) return false;
        *j=(Journal){.index=1,.r={.magic=MAGIC,.schema=1,.confirmed=SLOT_A,
                      .confirmed_id=pair(SLOT_A),.pending=NO_SLOT}};
        return j->r.confirmed_id && save(j);
    }
    uint32_t diff=copies[1].sequence-copies[0].sequence;
    if (a && b && diff!=1 && diff!=UINT32_MAX) return false;
    j->index=b && (!a || diff==1);
    j->r=copies[j->index];
    return true;
}

static void clear_pending(BootRecord *r)
{
    r->pending=NO_SLOT;
    r->pending_id=r->attempts=0;
}

bool boot_select(Selection *out)
{
    Journal j;
    if (!out || !load(&j,true)) return false;
    BootRecord *r=&j.r;
    if (r->pending!=NO_SLOT) {
        if (r->attempts && pair(r->pending)==r->pending_id) {
            --r->attempts; /* Charge the trial before releasing either core. */
            if (!save(&j)) return false;
            *out=(Selection){r->pending,r->pending_id,r->sequence,1};
            return true;
        }
        clear_pending(r);
        if (!save(&j)) return false;
    }
    if (pair(r->confirmed)!=r->confirmed_id) return false;
    *out=(Selection){r->confirmed,r->confirmed_id,r->sequence,0};
    return true;
}

bool boot_request(const Selection *s, unsigned target, unsigned attempts)
{
    Journal j;
    BootRecord *r=&j.r;
    if (!s || target>=NO_SLOT || !attempts || attempts>MAX_TRIES || !load(&j,false) ||
        r->pending!=NO_SLOT || r->sequence!=s->sequence || r->confirmed!=s->slot ||
        r->confirmed_id!=s->release || target==s->slot) return false;
    r->pending=target;
    r->attempts=attempts;
    r->pending_id=pair(target);
    return r->pending_id && save(&j);
}

bool boot_confirm(const Selection *s)
{
    Journal j;
    BootRecord *r=&j.r;
    if (!s || !s->trial || !load(&j,false) || r->sequence!=s->sequence ||
        r->pending!=s->slot || r->pending==NO_SLOT || r->pending_id!=s->release)
        return false;
    r->confirmed=r->pending;
    r->confirmed_id=r->pending_id;
    clear_pending(r);
    return save(&j);
}
