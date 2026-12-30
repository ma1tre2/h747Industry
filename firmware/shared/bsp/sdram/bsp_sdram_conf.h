#pragma once
#define RAM_BASE_ADDR 0xD0000000UL
#define RAM_BYTES (32UL * 1024 * 1024)
#define RAM_CLOCK_HZ 100000000UL
#define RAM_REFRESH_ROWS 4096UL
#define RAM_REFRESH_MS 64UL
#define RAM_REFRESH_COUNT ((RAM_CLOCK_HZ / 1000UL * RAM_REFRESH_MS) / RAM_REFRESH_ROWS - 20UL)
#ifdef ATLAS_BENCH
#define RAM_MODE_VALUE 0x230U /* ChipVerse IS42S32800J model requires CAS 3 */
#else
#define RAM_MODE_VALUE 0x220U /* burst 1, sequential, CAS 2, single write burst */
#endif
