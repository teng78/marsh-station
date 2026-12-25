#pragma once
#define S2_BASE 0x00700000u
#define S2_CONTROL (S2_BASE+0x0u)
#define S2_STATUS (S2_BASE+0x4u)
#define S2_CRC (S2_BASE+0x8u)
#define S2_LEVEL (S2_BASE+0xcu)
#define S2_ARM (S2_BASE+0x10u)
#define S2_ACTION (S2_BASE+0x14u)
#define S2_TRACE (S2_BASE+0x18u)
#define S2_SERVICE (S2_BASE+0x1cu)
#define S2_PEAK (S2_BASE+0x20u)
#define S2_ELAPSED (S2_BASE+0x24u)
#define S2_TX (S2_BASE+0x800u)
#define S2_DATA (S2_BASE+0x400u)
