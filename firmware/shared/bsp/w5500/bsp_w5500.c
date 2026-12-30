#include "bsp_w5500.h"
#include "bsp_w5500_conf.h"
#include "device_port.h"

enum { COMMON=0, SOCK=1, TX=2, RX=3 };
enum { MR=0, CR=1, IR=2, SR=3, PORT=4, DIPR=12, TX_FSR=32, TX_WR=36, RX_RSR=38, RX_RD=40 };
enum { OPEN=1, CONNECT=4, CLOSE=16, SEND=32, RECV=64, TIMEOUT=8, SEND_OK=16 };
#define TRY(call) do { DeviceStatus result_ = (call); if (result_ != DEV_OK) return result_; } while (0)
#define READ(b,a,p,n) port_wiz_transfer(b,a,NULL,p,n)
#define WRITE(b,a,p,n) port_wiz_transfer(b,a,p,NULL,n)

static DeviceStatus put(uint16_t reg, uint8_t val)
{
    return WRITE(SOCK,reg,&val,1);
}

static DeviceStatus put16(uint16_t reg, uint16_t val)
{
    uint8_t b[2] = {val >> 8, (uint8_t)val};
    return WRITE(SOCK,reg,b,2);
}

static DeviceStatus get16(uint16_t reg, uint16_t *v)
{
    uint8_t b[2];
    TRY(READ(SOCK,reg,b,2));
    *v = ((uint16_t)b[0] << 8) | b[1];
    return DEV_OK;
}

/* Counters may change between the two bytes of a read. */
static DeviceStatus stable(uint16_t reg, uint16_t *value)
{
    uint16_t prev;
    TRY(get16(reg,&prev));
    for (unsigned i=0; i<8; ++i) {
        TRY(get16(reg,value));
        if (*value == prev) return prev <= WIZ_BUFFER ? DEV_OK : DEV_IO;
        prev = *value;
    }
    return DEV_BUSY;
}

static DeviceStatus wait_reg(uint16_t reg, uint8_t want)
{
    for (unsigned i=0; i<WIZ_POLLS; ++i) {
        uint8_t v;
        TRY(READ(SOCK,reg,&v,1));
        if (reg == IR) {
            if (v & TIMEOUT) return DEV_TIMEOUT;
            if (v & want) return DEV_OK;
        } else if (v == want) return DEV_OK;
        if (reg == SR && v == 0) return DEV_NOT_READY;
        port_wait_ms(1);
    }
    return DEV_TIMEOUT;
}

static DeviceStatus command(uint8_t cmd)
{
    TRY(put(CR,cmd));
    return wait_reg(CR,0);
}

DeviceStatus BSP_W5500_Init(const WizNetwork *network)
{
    if (!network) return DEV_INVALID;
    port_wiz_reset();
    uint8_t version;
    TRY(READ(COMMON,0x39,&version,1));
    if (version != 4) return DEV_NO_DEVICE;
    TRY(WRITE(COMMON,1,network->gateway,4));
    TRY(WRITE(COMMON,5,network->mask,4));
    TRY(WRITE(COMMON,9,network->mac,6));
    return WRITE(COMMON,15,network->ip,4);
}

DeviceStatus BSP_W5500_Link(bool *up)
{
    if (!up) return DEV_INVALID;
    uint8_t phy;
    TRY(READ(COMMON,0x2e,&phy,1));
    if (phy == 0xff) return DEV_NO_DEVICE;
    *up = (phy & 1) != 0;
    return DEV_OK;
}

DeviceStatus BSP_W5500_Close(void)
{
    TRY(command(CLOSE));
    return put(IR,0x1f);
}

DeviceStatus BSP_W5500_Connect(uint16_t local, const uint8_t remote[4], uint16_t port)
{
    if (!local || !port || !remote) return DEV_INVALID;
    bool up;
    TRY(BSP_W5500_Link(&up));
    if (!up) return DEV_NOT_READY;
    TRY(BSP_W5500_Close());
    TRY(put(MR,1));
    TRY(put16(PORT,local));
    TRY(command(OPEN));
    TRY(wait_reg(SR,0x13));
    TRY(WRITE(SOCK,DIPR,remote,4));
    TRY(put16(DIPR+4,port));
    TRY(command(CONNECT));
    return wait_reg(SR,0x17);
}

DeviceStatus BSP_W5500_Send(const uint8_t *data, uint16_t n)
{
    if (!data || !n || n > WIZ_BUFFER) return DEV_INVALID;
    uint8_t state;
    TRY(READ(SOCK,SR,&state,1));
    if (state != 0x17) return DEV_NOT_READY;
    uint16_t free_bytes, wr;
    TRY(stable(TX_FSR,&free_bytes));
    if (free_bytes < n) return DEV_BUSY;
    TRY(get16(TX_WR,&wr));
    TRY(put(IR,SEND_OK|TIMEOUT));
    TRY(WRITE(TX,wr,data,n));
    TRY(put16(TX_WR,wr+n));
    TRY(command(SEND));
    TRY(wait_reg(IR,SEND_OK));
    return put(IR,SEND_OK);
}

DeviceStatus BSP_W5500_Receive(uint8_t *out, uint16_t capacity, uint16_t *count)
{
    if (!count) return DEV_INVALID;
    *count = 0;
    if (!out || !capacity) return DEV_INVALID;
    uint16_t n, rd;
    TRY(stable(RX_RSR,&n));
    if (!n) return DEV_NOT_READY;
    if (n > capacity) n = capacity;
    TRY(get16(RX_RD,&rd));
    TRY(READ(RX,rd,out,n));
    TRY(put16(RX_RD,rd+n));
    TRY(command(RECV));
    *count = n;
    return DEV_OK;
}
