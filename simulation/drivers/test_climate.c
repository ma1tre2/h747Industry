#include <assert.h>
#include <string.h>
#include "bsp_climate.h"
#include "bsp_rs485.h"
#include "modbus_rtu.h"
#include "rs485_port.h"
static uint8_t frame[9] = {1,4,4,0x27,0x1a,2,20};
static size_t pos, len;
uint32_t rs485_port_ms(void) { return 0; }
RS485_Status BSP_RS485_Send(const uint8_t *p, size_t n, uint32_t t)
{
    const uint8_t req[] = {1,4,0,0,0,2,0x71,0xcb};
    assert(t && n == sizeof req && !memcmp(p,req,n));
    pos = 0;
    return RS485_OK;
}
RS485_Status BSP_RS485_Receive(uint8_t *p,size_t n,size_t *got,uint32_t t)
{
    assert(t && pos + n <= len);
    memcpy(p, frame+pos, n);
    *got = n;
    pos += n;
    return RS485_OK;
}
static void finish(size_t size)
{
    len = size;
    uint16_t crc = rtu_crc(frame,size-2);
    frame[size-2] = (uint8_t)crc;
    frame[size-1] = crc >> 8;
}
int main(void)
{
    ClimateSample s;
    uint8_t code;
    finish(9);
    assert(BSP_Climate_Read(&s,&code)==DEV_OK && s.temperature_x10==-10 && s.humidity_x10==532);
    frame[8] ^= 1;
    assert(BSP_Climate_Read(&s,&code)==DEV_CRC);
    frame[5]=4;
    finish(9);
    assert(BSP_Climate_Read(&s,&code)==DEV_RANGE);
    frame[1]=0x84;
    frame[2]=2;
    finish(5);
    assert(BSP_Climate_Read(&s,&code)==DEV_EXCEPTION && code==2);
    frame[0]=2;
    assert(BSP_Climate_Read(&s,&code)==DEV_PROTOCOL && !code && s.temperature_x10==-10);
    assert(rtu_read_inputs(1,65535,2,frame)==RTU_INVALID);
}
