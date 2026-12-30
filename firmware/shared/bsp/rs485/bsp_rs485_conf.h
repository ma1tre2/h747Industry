#pragma once

/* CM4 MAX485 profile. Keep aligned with application/cubemx/Max485. */
#define RS485_BAUD          9600U
#define RS485_RX_TIMEOUT_MS 100U
#define RS485_TX_TIMEOUT_MS 300U
#define RS485_TX_CAPACITY   256U
#define RS485_RX_CAPACITY   256U
#define RS485_TX_PG         14U
#define RS485_RX_PG         9U
#define RS485_DE_PG         6U
#define RS485_NRE_PA        15U
#define RS485_AF            7U
#if defined(USE_HAL_DRIVER)
#define RS485_PCLK2_HZ      100000000U
#define RS485_CORE_HZ       200000000U
#elif defined(CHIPVERSE_DUAL_TEST)
#define RS485_PCLK2_HZ      200000000U
#define RS485_CORE_HZ       200000000U
#else
#define RS485_PCLK2_HZ      32000000U
#define RS485_CORE_HZ       64000000U
#endif
