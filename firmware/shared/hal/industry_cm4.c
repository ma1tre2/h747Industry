/* The target uses CubeMX initialization and HAL time, not the simulation clocks. */
#include "adc.h"
#include "usart.h"
#include "device_port.h"
#include "rs485_port.h"
#include "bsp_water_conf.h"

bool rs485_port_init(void)
{
    return huart6.Instance == USART6 && (USART6->CR1 & USART_CR1_UE);
}
uint32_t rs485_port_ms(void) { return HAL_GetTick(); }
void port_wait_ms(uint32_t ms) { HAL_Delay(ms); }
void rs485_port_nre(bool high)
{
    HAL_GPIO_WritePin(RS485_nRE_GPIO_Port,RS485_nRE_Pin,high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
void rs485_port_de(bool high)
{
    HAL_GPIO_WritePin(RS485_DE_GPIO_Port,RS485_DE_Pin,high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

uint32_t rs485_port_status(void)
{
    uint32_t s=USART6->ISR;
    return ((s & USART_ISR_TXE_TXFNF) ? PORT_TX_READY : 0) |
           ((s & USART_ISR_TC) ? PORT_TC : 0) |
           ((s & USART_ISR_RXNE_RXFNE) ? PORT_RX_READY : 0) |
           ((s & (USART_ISR_PE|USART_ISR_FE|USART_ISR_NE|USART_ISR_ORE)) ? PORT_ERROR : 0);
}
void rs485_port_clear(void)
{
    USART6->RQR=USART_RQR_RXFRQ;
    USART6->ICR=USART_ICR_PECF|USART_ICR_FECF|USART_ICR_NECF|USART_ICR_ORECF;
}
void rs485_port_write(uint8_t byte) { USART6->TDR=byte; }
uint8_t rs485_port_read(void) { return (uint8_t)USART6->RDR; }

DeviceStatus port_adc_sample(uint16_t *value)
{
    static bool calibrated;
    if (!calibrated) {
        if (HAL_ADCEx_Calibration_Start(&hadc1,ADC_CALIB_OFFSET,ADC_SINGLE_ENDED)!=HAL_OK)
            return DEV_IO;
        calibrated=true;
    }
    if (HAL_ADC_Start(&hadc1)!=HAL_OK) return DEV_IO;
    HAL_StatusTypeDef rc=HAL_ADC_PollForConversion(&hadc1,WATER_TIMEOUT_MS);
    if (rc==HAL_OK) *value=(uint16_t)HAL_ADC_GetValue(&hadc1);
    if (HAL_ADC_Stop(&hadc1)!=HAL_OK) return DEV_IO;
    return rc==HAL_OK ? DEV_OK : (rc==HAL_TIMEOUT ? DEV_TIMEOUT : DEV_IO);
}
