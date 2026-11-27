/** @file
  Nuvoton NCT6687D embedded controller (hardware monitor) definitions.

  The register layout is taken from coreboot
  src/superio/nuvoton/nct6687d/nct6687d_hwm.h and nct6687d_ec.h.

  Copyright (c) 2026, 3mdeb Sp. z o.o. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#ifndef NCT6687D_HWM_H_
#define NCT6687D_HWM_H_

#include <Uefi.h>
#include <Guid/Nct6687dHwmGuid.h>

//
// Super I/O configuration space.
//
#define SIO_ENTER_KEY                 0x87
#define SIO_EXIT_KEY                  0xAA
#define SIO_LDN_SEL_REG               0x07
#define SIO_CHIP_ID_HI_REG            0x20
#define SIO_CHIP_ID_LO_REG            0x21
#define SIO_ACTIVATE_REG              0x30
#define SIO_IO_BASE_HI_REG            0x60
#define SIO_IO_BASE_LO_REG            0x61

#define NCT6687D_LDN_EC               0x0B
#define NCT6687D_CHIP_ID              0xD590
#define NCT6687D_CHIP_ID_MASK         0xFFF0

//
// EC space access. Port 0 is reserved for firmware, port 1 for the OS.
//
#define EC_PORT0_PAGE                 0
#define EC_PORT0_INDEX                1
#define EC_PORT0_DATA                 2

//
// Page is concatenated with the register offset, as in coreboot.
//
#define EC_PAGE_REG(page, reg)        ((UINT16)(((page) << 8) + (reg)))

//
// Page 1 - monitoring. Fan numbers are 1-based like in coreboot.
//
#define SENSOR_READ_HI_REG(x)         EC_PAGE_REG (1, 0x00 + 2 * (x))
#define SENSOR_READ_LO_REG(x)         EC_PAGE_REG (1, 0x01 + 2 * (x))
#define FAN_RPM_READ_HI_REG(fan)      EC_PAGE_REG (1, 0x40 + 2 * ((fan) - 1))
#define FAN_RPM_READ_LO_REG(fan)      EC_PAGE_REG (1, 0x41 + 2 * ((fan) - 1))
#define FAN_DUTY_REG(fan) \
  (((fan) > 8) ? EC_PAGE_REG (8, 0xf0 + ((fan) - 9)) : EC_PAGE_REG (1, 0x60 + ((fan) - 1)))
#define FANIN_ERROR_STS_REG(x)        EC_PAGE_REG (1, 0x7C + (x))
#define HWM_CONFIG_REG                EC_PAGE_REG (1, 0x80)
#define FAN_POLLING_RATE_REG          EC_PAGE_REG (1, 0x87)
#define FANIN_CFG_REG(fan)            EC_PAGE_REG (1, 0xc0 + ((fan) - 1))
#define FANOUT_CFG_REG(fan)           EC_PAGE_REG (1, 0xd0 + ((fan) - 1))
#define   HWM_EN                      (1 << 7)
#define SENSOR_CFG_REG(x)             EC_PAGE_REG (1, 0xa0 + (x))
#define   SENSOR_SRC_SEL_MASK         0x7f

//
// Page 6 - EC firmware information.
//
#define CHIP_ID0_REG                  EC_PAGE_REG (6, 0x00)
#define CHIP_ID1_REG                  EC_PAGE_REG (6, 0x01)
#define FW_BUILD_YEAR_REG             EC_PAGE_REG (6, 0x04)  // years since 2000
#define FW_BUILD_MONTH_REG            EC_PAGE_REG (6, 0x05)
#define FW_BUILD_DAY_REG              EC_PAGE_REG (6, 0x06)
#define FW_VER0_REG                   EC_PAGE_REG (6, 0x08)
#define FW_VER1_REG                   EC_PAGE_REG (6, 0x09)

//
// Page 8 - step times.
//
#define FAN_STEP_UP_TIME_REG(fan)     EC_PAGE_REG (8, 0x1a + ((fan) - 1))
#define FAN_STEP_DOWN_TIME_REG(fan)   EC_PAGE_REG (8, 0x24 + ((fan) - 1))

//
// Page 9 - fan algorithm control.
//
#define FAN_MTZ_DCS_DATA_REG(x, fan)  EC_PAGE_REG (9, 0x10 + (x) + 4 * ((fan) - 1))
#define FAN_MODE_SEL_REG(fan)         EC_PAGE_REG (9, 0xD0 + ((fan) - 1))
#define   FAN_MODE_SEL_MASK           0x0f
#define     FAN_MODE_MANUAL           0
#define     FAN_MODE_SMART_FAN_IV     3

//
// Page 10 - fan function control.
//
#define FAN_MANUAL_EN_REG(fan) \
  (((fan) > 8) ? EC_PAGE_REG (8, 0x0f) : EC_PAGE_REG (10, 0x00))
#define   FAN_MANUAL_EN(fan)          (1 << (((fan) - 1) % 8))

#define FAN_CFG_CTRL_REG              EC_PAGE_REG (10, 0x01)
#define   FAN_CFG_DONE                (1 << 6)
#define   FAN_CFG_REQUEST             (1 << 7)

#define FAN_FUNCTION_CTRL(fan) \
  (((fan) > 8) ? EC_PAGE_REG (8, 0xe0 + ((fan) - 9)) : EC_PAGE_REG (10, 0x08 + ((fan) - 1)))
#define   FAN_FUN_UNIT_RPM            (1 << 7)

#define FAN_MANUAL_VALUE_REG(fan) \
  (((fan) > 8) ? EC_PAGE_REG (8, 0xe8 + ((fan) - 9)) : EC_PAGE_REG (10, 0x28 + ((fan) - 1)))

//
// Page 11 - Smart Fan IV.
//
#define FAN_SF4_TEMP_LVL_REG(fan, lvl)        EC_PAGE_REG (11, 0x00 + (lvl) + 24 * ((fan) - 1))
#define FAN_SF4_PWM_RPM_LVL_HI_REG(fan, lvl)  EC_PAGE_REG (11, 0x07 + (lvl) * 2 + 24 * ((fan) - 1))
#define FAN_SF4_PWM_RPM_LVL_LO_REG(fan, lvl)  EC_PAGE_REG (11, 0x08 + (lvl) * 2 + 24 * ((fan) - 1))

//
// Page 12 - fan engine status.
//
#define FAN_ENGINE_STS_REG            EC_PAGE_REG (12, 0xf8)
#define   FAN_CFG_PHASE               (1 << 3)
#define   FAN_CFG_INVALID             (1 << 4)
#define   FAN_CFG_CHECK_DONE          (1 << 5)
#define   FAN_CFG_LOCK                (1 << 6)
#define FAN_LAST_ERROR_CODE_REG       EC_PAGE_REG (12, 0xf9)
#define FAN_CHANNEL_EN_REG(fan) \
  (((fan) > 8) ? EC_PAGE_REG (12, 0xfb) : EC_PAGE_REG (12, 0xfc))
#define   FAN_CHANNEL_EN(fan)         (1 << (((fan) - 1) % 8))

#define FAN_PWM_PERCENT_TO_HEX(x)     ((UINT8)(((x) * 255) / 100))
#define FAN_PWM_HEX_TO_PERCENT(x)     ((UINT8)((((x) * 100) + 127) / 255))

//
// Sensor source selection values (subset of coreboot chip.h).
//
#define SRC_TD0P_CURRENT_MODE         0x02
#define SRC_THERMISTOR15              0x09
#define SRC_THERMISTOR16              0x0A
#define SRC_THERMISTOR0               0x0B
#define SRC_THERMISTOR1               0x0C
#define SRC_PECI_AGENT0_DOMAIN0       0x20
#define SRC_PCH_CHIP                  0x31
#define SRC_AMD_TSI_ADDRESS_0x98      0x46
#define SRC_VCC                       0x60
#define SRC_VSB                       0x61
#define SRC_AVSB                      0x62
#define SRC_VTT                       0x63
#define SRC_VBAT                      0x64
#define SRC_VREF                      0x65
#define SRC_VIN(x)                    (0x66 + (x))

//
// Board profiles.
//
typedef struct {
  CONST CHAR16    *Label;
  UINT8           Slot;        // monitor slot programmed by coreboot (0-31)
  UINT8           Source;      // source coreboot assigned to the slot
  UINT8           Multiplier;  // external voltage divider, voltages only
} NCT6687D_SENSOR_PROFILE;

typedef struct {
  CONST CHAR16    *Label;
  UINT8           TempSource;  // index into NCT6687D_BOARD_PROFILE.Temps
  UINT8           Temp[NCT6687D_HWM_CURVE_POINTS];
  UINT8           Duty[NCT6687D_HWM_CURVE_POINTS];
} NCT6687D_FAN_PROFILE;

typedef struct {
  UINT8                            BoardId;
  CONST CHAR8                      *SmbiosMatch;   // substring of the board name
  CONST CHAR16                     *Name;
  UINT16                           SioPort;
  UINT8                            NumFans;
  UINT8                            NumTemps;
  UINT8                            NumVolts;
  CONST NCT6687D_FAN_PROFILE       *Fans;
  CONST NCT6687D_SENSOR_PROFILE    *Temps;
  CONST NCT6687D_SENSOR_PROFILE    *Volts;
} NCT6687D_BOARD_PROFILE;

extern CONST NCT6687D_BOARD_PROFILE  gNct6687dBoardProfiles[];
extern CONST UINTN                   gNct6687dBoardProfileCount;

//
// Hardware access (Nct6687dHwm.c).
//
BOOLEAN
Nct6687dDetect (
  IN  UINT16  SioPort,
  OUT UINT16  *ChipId,
  OUT UINT16  *EcBase
  );

UINT8
Nct6687dEcRead (
  IN UINT16  EcBase,
  IN UINT16  PageReg
  );

VOID
Nct6687dEcWrite (
  IN UINT16  EcBase,
  IN UINT16  PageReg,
  IN UINT8   Value
  );

EFI_STATUS
Nct6687dApplyFanSettings (
  IN UINT16                        EcBase,
  IN CONST NCT6687D_BOARD_PROFILE  *Board,
  IN UINTN                         FanIndex,
  IN CONST NCT6687D_FAN_SETTINGS   *Settings
  );

BOOLEAN
Nct6687dFanSettingsMatch (
  IN UINT16                        EcBase,
  IN CONST NCT6687D_BOARD_PROFILE  *Board,
  IN UINTN                         FanIndex,
  IN CONST NCT6687D_FAN_SETTINGS   *Settings
  );

UINT16
Nct6687dReadTemperature (
  IN UINT16                         EcBase,
  IN CONST NCT6687D_SENSOR_PROFILE  *Sensor
  );

UINT16
Nct6687dReadVoltage (
  IN UINT16                         EcBase,
  IN CONST NCT6687D_SENSOR_PROFILE  *Sensor
  );

UINT16
Nct6687dReadFanRpm (
  IN UINT16  EcBase,
  IN UINTN   FanIndex
  );

UINT8
Nct6687dReadFanDuty (
  IN UINT16  EcBase,
  IN UINTN   FanIndex
  );

BOOLEAN
Nct6687dFanSettingsValid (
  IN CONST NCT6687D_BOARD_PROFILE  *Board,
  IN CONST NCT6687D_FAN_SETTINGS   *Settings
  );

VOID
Nct6687dGetDefaultConfig (
  IN  CONST NCT6687D_BOARD_PROFILE  *Board,
  OUT NCT6687D_HWM_CONFIG           *Config
  );

#endif
