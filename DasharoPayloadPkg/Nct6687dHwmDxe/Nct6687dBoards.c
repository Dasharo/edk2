/** @file
  Board profiles for the NCT6687D hardware monitor driver.

  The fan curves, temperature sources and the sensor slot assignment mirror
  the superio/nuvoton/nct6687d chip configuration in the coreboot devicetree
  of each board (src/mainboard/msi/<board>/devicetree.cb). coreboot programs
  those values on every boot, so they are the defaults restored by this
  driver. When changing a devicetree, update the matching profile here.

  Sensor labels and voltage divider multipliers come from the Linux nct6687
  driver (nct6687.c and sensors.d/Z690_PRO_A.conf).

  Copyright (c) 2026, 3mdeb Sp. z o.o. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "Nct6687dHwm.h"

#define BOARD_ID_MSI_MS7D25  1
#define BOARD_ID_MSI_MS7E06  2
#define BOARD_ID_MSI_MS7E56  3

//
// Smart Fan IV curves used by all MSI devicetrees.
//
#define CPU_FAN_CURVE \
  { 40, 55, 70, 85, 90, 95, 100 }, \
  { 13, 38, 63, 85, 90, 95, 100 }

#define PUMP_FAN_CURVE \
  { 32, 32, 32, 32, 32, 32, 32 }, \
  { 100, 100, 100, 100, 100, 100, 100 }

#define SYS_FAN_CURVE \
  { 10, 20, 30, 40, 50, 60, 70 }, \
  { 60, 60, 60, 60, 60, 60, 60 }

//
// The temp_src of every fan is { 1, 0, 0, 0 }, which selects monitor
// slot 0 (CPU temperature), i.e. index 0 of the temperature lists below.
//

//
// MSI PRO Z690-A (MS-7D25) and MSI PRO Z790-P (MS-7E06) share the same
// Super I/O wiring.
//
STATIC CONST NCT6687D_FAN_PROFILE  mMsiIntelFans[] = {
  { L"CPU_FAN",  0, CPU_FAN_CURVE  },
  { L"PUMP_FAN", 0, PUMP_FAN_CURVE },
  { L"SYS_FAN1", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN2", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN3", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN4", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN5", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN6", 0, SYS_FAN_CURVE  },
};

STATIC CONST NCT6687D_SENSOR_PROFILE  mMsiIntelTemps[] = {
  { L"CPU",        0, SRC_PECI_AGENT0_DOMAIN0, 1 },
  { L"System",     1, SRC_TD0P_CURRENT_MODE,   1 },
  { L"VRM MOS",    2, SRC_THERMISTOR15,        1 },
  { L"PCH",        3, SRC_PCH_CHIP,            1 },
  { L"CPU Socket", 4, SRC_THERMISTOR16,        1 },
  { L"PCIe x1",    5, SRC_THERMISTOR0,         1 },
  { L"M2_1",       6, SRC_THERMISTOR1,         1 },
};

STATIC CONST NCT6687D_SENSOR_PROFILE  mMsiIntelVolts[] = {
  { L"+12V",      16, SRC_VIN (0), 12 },
  { L"+5V",       17, SRC_VIN (1), 5  },
  { L"CPU Vcore", 18, SRC_VIN (2), 1  },
  { L"VIN3",      19, SRC_VIN (3), 1  },
  { L"DRAM",      20, SRC_VIN (4), 2  },
  { L"CPU SA",    21, SRC_VIN (5), 1  },
  { L"CPU AUX",   22, SRC_VIN (6), 2  },
  { L"VIN7",      23, SRC_VIN (7), 1  },
  { L"+3.3V",     24, SRC_VCC,     1  },
};

//
// MSI PRO B850-P WIFI (MS-7E56)
//
STATIC CONST NCT6687D_FAN_PROFILE  mMs7e56Fans[] = {
  { L"CPU_FAN",  0, CPU_FAN_CURVE  },
  { L"PUMP_FAN", 0, PUMP_FAN_CURVE },
  { L"SYS_FAN1", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN2", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN3", 0, SYS_FAN_CURVE  },
  { L"SYS_FAN4", 0, SYS_FAN_CURVE  },
};

STATIC CONST NCT6687D_SENSOR_PROFILE  mMs7e56Temps[] = {
  { L"CPU",        0, SRC_AMD_TSI_ADDRESS_0x98, 1 },
  { L"System",     1, SRC_TD0P_CURRENT_MODE,    1 },
  { L"VRM MOS",    2, SRC_THERMISTOR15,         1 },
  { L"Thermistor", 3, SRC_THERMISTOR1,          1 },
};

STATIC CONST NCT6687D_SENSOR_PROFILE  mMs7e56Volts[] = {
  { L"+12V",          16, SRC_VIN (0), 12 },
  { L"+5V",           17, SRC_VIN (1), 5  },
  { L"CPU SoC",       18, SRC_VIN (2), 1  },
  { L"DRAM",          19, SRC_VIN (3), 2  },
  { L"CPU Vcore",     20, SRC_VIN (4), 1  },
  { L"Chipset",       21, SRC_VIN (5), 1  },
  { L"VIN6",          22, SRC_VIN (6), 1  },
  { L"VIN7",          23, SRC_VIN (7), 1  },
  { L"+3.3V",         24, SRC_VCC,     1  },
  { L"+3.3V Standby", 25, SRC_VSB,     1  },
  { L"AVSB",          26, SRC_AVSB,    1  },
  { L"VTT",           27, SRC_VTT,     1  },
  { L"CMOS Battery",  28, SRC_VBAT,    1  },
  { L"VREF",          29, SRC_VREF,    1  },
};

#define PROFILE(Id, Match, BoardName, Port, FanList, TempList, VoltList) \
  {                                                                      \
    (Id), (Match), (BoardName), (Port),                                  \
    ARRAY_SIZE (FanList), ARRAY_SIZE (TempList), ARRAY_SIZE (VoltList),  \
    (FanList), (TempList), (VoltList)                                    \
  }

CONST NCT6687D_BOARD_PROFILE  gNct6687dBoardProfiles[] = {
  PROFILE (
    BOARD_ID_MSI_MS7D25,
    "MS-7D25",
    L"MSI PRO Z690-A (MS-7D25)",
    0x4E,
    mMsiIntelFans,
    mMsiIntelTemps,
    mMsiIntelVolts
    ),
  PROFILE (
    BOARD_ID_MSI_MS7E06,
    "MS-7E06",
    L"MSI PRO Z790-P (MS-7E06)",
    0x4E,
    mMsiIntelFans,
    mMsiIntelTemps,
    mMsiIntelVolts
    ),
  PROFILE (
    BOARD_ID_MSI_MS7E56,
    "MS-7E56",
    L"MSI PRO B850-P (MS-7E56)",
    0x4E,
    mMs7e56Fans,
    mMs7e56Temps,
    mMs7e56Volts
    ),
};

CONST UINTN  gNct6687dBoardProfileCount = ARRAY_SIZE (gNct6687dBoardProfiles);

STATIC_ASSERT (ARRAY_SIZE (mMsiIntelFans) <= NCT6687D_HWM_MAX_FANS, "Too many fans");
STATIC_ASSERT (ARRAY_SIZE (mMsiIntelTemps) <= NCT6687D_HWM_MAX_TEMPS, "Too many temperatures");
STATIC_ASSERT (ARRAY_SIZE (mMsiIntelVolts) <= NCT6687D_HWM_MAX_VOLTS, "Too many voltages");
STATIC_ASSERT (ARRAY_SIZE (mMs7e56Fans) <= NCT6687D_HWM_MAX_FANS, "Too many fans");
STATIC_ASSERT (ARRAY_SIZE (mMs7e56Temps) <= NCT6687D_HWM_MAX_TEMPS, "Too many temperatures");
STATIC_ASSERT (ARRAY_SIZE (mMs7e56Volts) <= NCT6687D_HWM_MAX_VOLTS, "Too many voltages");
