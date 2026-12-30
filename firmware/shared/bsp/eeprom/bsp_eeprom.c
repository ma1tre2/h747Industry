#include "bsp_eeprom.h"
#include "bsp_eeprom_conf.h"
#include "device_port.h"

static DeviceStatus transfer(uint16_t offset, const uint8_t *tx, uint8_t *rx, size_t size)
{
    if ((!tx && !rx) || !size) return DEV_INVALID;
    if (offset >= EE_BYTES || size > EE_BYTES - offset) return DEV_RANGE;
    const unsigned limit = tx ? EE_PAGE : EE_BLOCK;
    while (size) {
        uint16_t n = limit - (offset % limit);
        if (n > size) n = (uint16_t)size;
        uint8_t addr = EE_BASE | (offset / EE_BLOCK);
        DeviceStatus rc = port_ee_access(addr,(uint8_t)offset,tx,rx,n);
        if (rc != DEV_OK) return rc;
        if (tx) {
            for (unsigned i=0; i<EE_ACK_POLLS; ++i) {
                rc = port_ee_ready(addr);
                if (rc == DEV_OK) break;
                if (rc != DEV_BUSY) return rc;
                port_wait_ms(1);
            }
            if (rc != DEV_OK) return DEV_TIMEOUT;
            tx += n;
        } else rx += n;
        offset += n;
        size -= n;
    }
    return DEV_OK;
}

DeviceStatus BSP_EEPROM_Read(uint16_t offset, void *dst, size_t size)
{
    return transfer(offset,NULL,dst,size);
}

DeviceStatus BSP_EEPROM_Write(uint16_t offset, const void *src, size_t size)
{
    return transfer(offset,src,NULL,size);
}
