#include "main.h"
#include "device_port.h"
#include "bsp_touch_conf.h"

static void line(GPIO_TypeDef *port,uint16_t pin,bool high)
{
    HAL_GPIO_WritePin(port,pin,high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
static void sda(bool high) { line(TOUCH_SDA_GPIO_Port,TOUCH_SDA_Pin,high); }
static void scl(bool high) { line(TOUCH_SCL_GPIO_Port,TOUCH_SCL_Pin,high); }
static bool sense(void) { return HAL_GPIO_ReadPin(TOUCH_SDA_GPIO_Port,TOUCH_SDA_Pin)==GPIO_PIN_SET; }

/* Conservative minimum pulse width. No dependency on a running DWT counter. */
static void delay_us(unsigned us)
{
    uint32_t ticks=(SystemCoreClock/1000000U)*us;
    while (ticks--) __NOP();
}

static void edge(void) { delay_us(TOUCH_HALF_US); }

void port_touch_reset(uint8_t address)
{
    GPIO_InitTypeDef pin={0};
    pin.Pin=TOUCH_INT_Pin;
    pin.Mode=address==TOUCH_FT ? GPIO_MODE_INPUT : GPIO_MODE_OUTPUT_PP;
    pin.Pull=address==TOUCH_FT ? GPIO_PULLUP : GPIO_NOPULL;
    pin.Speed=GPIO_SPEED_FREQ_LOW;
    sda(true);
    scl(true);
    line(TOUCH_RST_GPIO_Port,TOUCH_RST_Pin,false);
    HAL_Delay(15);
    line(TOUCH_INT_GPIO_Port,TOUCH_INT_Pin,address==TOUCH_GT_HIGH);
    HAL_GPIO_Init(TOUCH_INT_GPIO_Port,&pin);
    HAL_Delay(2);
    line(TOUCH_RST_GPIO_Port,TOUCH_RST_Pin,true);
    HAL_Delay(8);
    if (address!=TOUCH_FT) {
        line(TOUCH_INT_GPIO_Port,TOUCH_INT_Pin,false);
        HAL_Delay(55);
        pin.Mode=GPIO_MODE_INPUT;
        HAL_GPIO_Init(TOUCH_INT_GPIO_Port,&pin);
    }
    HAL_Delay(100);
}

static bool high_clock(void)
{
    scl(true);
    for (unsigned i=0; i<TOUCH_STRETCH_US; ++i) {
        if (HAL_GPIO_ReadPin(TOUCH_SCL_GPIO_Port,TOUCH_SCL_Pin)==GPIO_PIN_SET) {
            edge();
            return true;
        }
        delay_us(1);
    }
    return false;
}

static DeviceStatus start(void)
{
    sda(true);
    edge();
    if (!high_clock()) return DEV_TIMEOUT;
    if (!sense()) return DEV_BUSY;
    sda(false);
    edge();
    scl(false);
    return DEV_OK;
}

static DeviceStatus bit(bool level,bool *sample)
{
    sda(level);
    edge();
    if (!high_clock()) return DEV_TIMEOUT;
    if (sample) *sample=sense();
    scl(false);
    edge();
    return DEV_OK;
}

static DeviceStatus send_byte(uint8_t v)
{
    for (unsigned mask=128; mask; mask>>=1)
        if (bit((v&mask)!=0,NULL)!=DEV_OK) return DEV_TIMEOUT;
    bool nack;
    if (bit(true,&nack)!=DEV_OK) return DEV_TIMEOUT;
    return nack ? DEV_NO_DEVICE : DEV_OK;
}

static DeviceStatus read_byte(uint8_t *out,bool last)
{
    uint8_t value=0;
    for (unsigned i=0; i<8; ++i) {
        bool one;
        if (bit(true,&one)!=DEV_OK) return DEV_TIMEOUT;
        value=(value<<1)|one;
    }
    *out=value;
    return bit(last,NULL);
}

DeviceStatus port_touch_io(uint8_t address,uint16_t reg,const uint8_t *tx,uint8_t *rx,uint16_t size)
{
    DeviceStatus rc=start();
    if (rc==DEV_OK) rc=send_byte(address<<1);
    if (rc==DEV_OK && address!=TOUCH_FT) rc=send_byte(reg>>8);
    if (rc==DEV_OK) rc=send_byte((uint8_t)reg);
    if (rx && rc==DEV_OK) {
        rc=start();
        if (rc==DEV_OK) rc=send_byte((address<<1)|1);
    }
    for (unsigned i=0; i<size && rc==DEV_OK; ++i)
        rc=tx ? send_byte(tx[i]) : read_byte(&rx[i],i+1U==size);
    scl(false);
    sda(false);
    edge();
    if (!high_clock()) rc=DEV_TIMEOUT;
    sda(true);
    edge();
    return rc;
}
