#include "device_port.h"
#include "spi.h"
#include "usart.h"
#include <string.h>
#include "i2c.h"
#include "fmc.h"
#include "ltdc.h"
#include "sdmmc.h"
#include "bsp_sdnand_conf.h"
#include "bsp_w5500_conf.h"
#include "bsp_eeprom_conf.h"
#include "bsp_lcd_conf.h"

static DeviceStatus status(HAL_StatusTypeDef rc)
{
    if (rc==HAL_OK) return DEV_OK;
    if (rc==HAL_TIMEOUT) return DEV_TIMEOUT;
    return rc==HAL_BUSY ? DEV_BUSY : DEV_IO;
}

void port_wait_ms(uint32_t ms) { HAL_Delay(ms); }

void port_report(const char *name,DeviceStatus rc)
{
    const char *suffix=rc==DEV_OK ? " OK\r\n" : " CHECK\r\n";
    HAL_UART_Transmit(&huart1,(const uint8_t *)name,strlen(name),50);
    HAL_UART_Transmit(&huart1,(const uint8_t *)suffix,strlen(suffix),50);
}

void port_wiz_reset(void)
{
    HAL_GPIO_WritePin(WIZ_CS_GPIO_Port,WIZ_CS_Pin,GPIO_PIN_SET);
    HAL_GPIO_WritePin(WIZ_RST_GPIO_Port,WIZ_RST_Pin,GPIO_PIN_RESET);
    HAL_Delay(WIZ_RESET_MS);
    HAL_GPIO_WritePin(WIZ_RST_GPIO_Port,WIZ_RST_Pin,GPIO_PIN_SET);
    HAL_Delay(WIZ_SETTLE_MS);
}

DeviceStatus port_wiz_transfer(uint8_t block,uint16_t offset,const uint8_t *tx,
                               uint8_t *rx,uint16_t size)
{
    uint8_t h[3]={offset>>8,(uint8_t)offset,(uint8_t)((block<<3)|(tx ? 4 : 0))};
    uint8_t discard[32],zeros[32]={0};
    HAL_GPIO_WritePin(WIZ_CS_GPIO_Port,WIZ_CS_Pin,GPIO_PIN_RESET);
    HAL_StatusTypeDef rc=HAL_SPI_TransmitReceive(&hspi1,h,discard,3,WIZ_IO_MS);
    while (size && rc==HAL_OK) {
        uint16_t n=size>sizeof discard ? sizeof discard : size;
        rc=HAL_SPI_TransmitReceive(&hspi1,tx ? tx : zeros,rx ? rx : discard,n,WIZ_IO_MS);
        if (tx) tx+=n;
        if (rx) rx+=n;
        size-=n;
    }
    HAL_GPIO_WritePin(WIZ_CS_GPIO_Port,WIZ_CS_Pin,GPIO_PIN_SET);
    return status(rc);
}

DeviceStatus port_ee_access(uint8_t address,uint8_t offset,const uint8_t *tx,
                            uint8_t *rx,uint16_t size)
{
    uint16_t dev=(uint16_t)address<<1;
    if (tx) return status(HAL_I2C_Mem_Write(&hi2c4,dev,offset,I2C_MEMADD_SIZE_8BIT,
                                           (uint8_t *)tx,size,EE_IO_MS));
    return status(HAL_I2C_Mem_Read(&hi2c4,dev,offset,I2C_MEMADD_SIZE_8BIT,rx,size,EE_IO_MS));
}
DeviceStatus port_ee_ready(uint8_t address)
{
    HAL_StatusTypeDef rc=HAL_I2C_IsDeviceReady(&hi2c4,address<<1,1,3);
    if (rc==HAL_ERROR && !(hi2c4.ErrorCode & (HAL_I2C_ERROR_BERR|HAL_I2C_ERROR_ARLO)))
        return DEV_BUSY;
    return status(rc);
}

void port_cache_sync(void *buffer,size_t bytes,bool invalidate)
{
    __DSB();
    if (SCB->CCR & SCB_CCR_DC_Msk) {
        if (invalidate) SCB_InvalidateDCache_by_Addr(buffer,(int32_t)bytes);
        else SCB_CleanDCache_by_Addr(buffer,(int32_t)bytes);
    }
    __DSB();
}

DeviceStatus port_sd_info(uint32_t *sectors)
{
    HAL_SD_CardInfoTypeDef info;
    if (hsd2.Instance!=SDMMC2 || HAL_SD_GetState(&hsd2)!=HAL_SD_STATE_READY)
        return DEV_NOT_READY;
    if (HAL_SD_GetCardInfo(&hsd2,&info)!=HAL_OK || info.LogBlockSize!=SD_BLOCK_BYTES)
        return DEV_NO_DEVICE;
    *sectors=info.LogBlockNbr;
    return DEV_OK;
}

DeviceStatus port_sd_io(bool write,uint32_t sector,uint8_t *buffer,uint32_t timeout)
{
    uint32_t start=HAL_GetTick();
    HAL_StatusTypeDef rc=write ? HAL_SD_WriteBlocks_DMA(&hsd2,buffer,sector,1)
                               : HAL_SD_ReadBlocks_DMA(&hsd2,buffer,sector,1);
    if (rc!=HAL_OK) return status(rc);
    for (;;) {
        if (HAL_SD_GetError(&hsd2)!=HAL_SD_ERROR_NONE) {
            HAL_SD_Abort(&hsd2);
            return DEV_IO;
        }
        if (HAL_SD_GetState(&hsd2)==HAL_SD_STATE_READY &&
            HAL_SD_GetCardState(&hsd2)==HAL_SD_CARD_TRANSFER) return DEV_OK;
        if ((uint32_t)(HAL_GetTick()-start)>=timeout) {
            HAL_SD_Abort(&hsd2);
            return DEV_TIMEOUT;
        }
    }
}

DeviceStatus port_ram_command(RamCommand cmd,unsigned argument)
{
    const uint32_t mode[]={FMC_SDRAM_CMD_CLK_ENABLE,FMC_SDRAM_CMD_PALL,
                           FMC_SDRAM_CMD_AUTOREFRESH_MODE,FMC_SDRAM_CMD_LOAD_MODE};
    FMC_SDRAM_CommandTypeDef c={0};
    c.CommandMode=mode[cmd];
    c.CommandTarget=FMC_SDRAM_CMD_TARGET_BANK2;
    c.AutoRefreshNumber=cmd==RAM_REFRESH ? argument : 1;
    c.ModeRegisterDefinition=cmd==RAM_MODE ? argument : 0;
    return status(HAL_SDRAM_SendCommand(&hsdram2,&c,100));
}

DeviceStatus port_ram_refresh(unsigned count)
{
    return status(HAL_SDRAM_ProgramRefreshRate(&hsdram2,count));
}

DeviceStatus port_display_start(void)
{
    HAL_GPIO_WritePin(LCD_PWR_GPIO_Port,LCD_PWR_Pin,GPIO_PIN_SET);
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port,LCD_RST_Pin,GPIO_PIN_RESET);
    HAL_Delay(LCD_RESET_MS);
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port,LCD_RST_Pin,GPIO_PIN_SET);
    HAL_Delay(LCD_SETTLE_MS);
    MX_LTDC_Init();
    return hltdc.State==HAL_LTDC_STATE_READY ? DEV_OK : DEV_IO;
}

void port_display_backlight(bool on)
{
    HAL_GPIO_WritePin(LCD_BL_GPIO_Port,LCD_BL_Pin,on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
