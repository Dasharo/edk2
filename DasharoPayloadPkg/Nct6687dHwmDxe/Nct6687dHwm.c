/** @file
  Nuvoton NCT6687D embedded controller access and fan programming.

  Ported from coreboot src/superio/nuvoton/nct6687d/nct6687d_ec.c and
  nct6687d_hwm.c.

  Copyright (c) 2026, 3mdeb Sp. z o.o. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/UefiBootServicesTableLib.h>

#include "Nct6687dHwm.h"

#define EC_HANDSHAKE_TIMEOUT_MS  1000

STATIC
UINT8
SioRead (
  IN UINT16  Port,
  IN UINT8   Reg
  )
{
  IoWrite8 (Port, Reg);
  return IoRead8 (Port + 1);
}

STATIC
VOID
SioWrite (
  IN UINT16  Port,
  IN UINT8   Reg,
  IN UINT8   Value
  )
{
  IoWrite8 (Port, Reg);
  IoWrite8 (Port + 1, Value);
}

/**
  Check that an NCT6687D sits at the given Super I/O port and that its EC
  logical device is enabled. Returns the EC I/O base assigned by coreboot.
**/
BOOLEAN
Nct6687dDetect (
  IN  UINT16  SioPort,
  OUT UINT16  *ChipId,
  OUT UINT16  *EcBase
  )
{
  UINT8  Active;

  IoWrite8 (SioPort, SIO_ENTER_KEY);
  IoWrite8 (SioPort, SIO_ENTER_KEY);

  *ChipId = (UINT16)((SioRead (SioPort, SIO_CHIP_ID_HI_REG) << 8) |
                     SioRead (SioPort, SIO_CHIP_ID_LO_REG));

  if ((*ChipId & NCT6687D_CHIP_ID_MASK) != NCT6687D_CHIP_ID) {
    IoWrite8 (SioPort, SIO_EXIT_KEY);
    DEBUG ((DEBUG_INFO, "NCT6687D: unexpected chip ID 0x%04x at port 0x%x\n", *ChipId, SioPort));
    return FALSE;
  }

  SioWrite (SioPort, SIO_LDN_SEL_REG, NCT6687D_LDN_EC);
  Active  = SioRead (SioPort, SIO_ACTIVATE_REG);
  *EcBase = (UINT16)((SioRead (SioPort, SIO_IO_BASE_HI_REG) << 8) |
                     SioRead (SioPort, SIO_IO_BASE_LO_REG));

  IoWrite8 (SioPort, SIO_EXIT_KEY);

  if (((Active & 1) == 0) || (*EcBase == 0) || (*EcBase == 0xFFFF)) {
    DEBUG ((DEBUG_INFO, "NCT6687D: EC logical device disabled or has no I/O base\n"));
    return FALSE;
  }

  return TRUE;
}

UINT8
Nct6687dEcRead (
  IN UINT16  EcBase,
  IN UINT16  PageReg
  )
{
  UINT8  Value;

  // Writing 0xff first is needed to set the page
  IoWrite8 (EcBase + EC_PORT0_PAGE, 0xFF);
  IoWrite8 (EcBase + EC_PORT0_PAGE, (UINT8)(PageReg >> 8));
  IoWrite8 (EcBase + EC_PORT0_INDEX, (UINT8)PageReg);
  Value = IoRead8 (EcBase + EC_PORT0_DATA);
  // Writing 0xff is needed at the end of the transaction
  IoWrite8 (EcBase + EC_PORT0_PAGE, 0xFF);

  return Value;
}

VOID
Nct6687dEcWrite (
  IN UINT16  EcBase,
  IN UINT16  PageReg,
  IN UINT8   Value
  )
{
  IoWrite8 (EcBase + EC_PORT0_PAGE, 0xFF);
  IoWrite8 (EcBase + EC_PORT0_PAGE, (UINT8)(PageReg >> 8));
  IoWrite8 (EcBase + EC_PORT0_INDEX, (UINT8)PageReg);
  IoWrite8 (EcBase + EC_PORT0_DATA, Value);
  IoWrite8 (EcBase + EC_PORT0_PAGE, 0xFF);
}

STATIC
VOID
EcAndOr (
  IN UINT16  EcBase,
  IN UINT16  PageReg,
  IN UINT8   AndMask,
  IN UINT8   OrMask
  )
{
  UINT8  Value;

  Value = Nct6687dEcRead (EcBase, PageReg);
  Nct6687dEcWrite (EcBase, PageReg, (Value & AndMask) | OrMask);
}

/**
  Ask the EC firmware to unlock the fan configuration register set.
  Mirrors unlock_fan_register_set() in coreboot.
**/
STATIC
BOOLEAN
UnlockFanRegisterSet (
  IN UINT16  EcBase
  )
{
  UINT8  Status;
  UINTN  Timeout;

  Status = Nct6687dEcRead (EcBase, FAN_ENGINE_STS_REG);
  if (((Status & FAN_CFG_LOCK) == 0) && ((Status & FAN_CFG_PHASE) != 0)) {
    return TRUE;
  }

  // Wait until EC exits config phase and config request is clear
  for (Timeout = EC_HANDSHAKE_TIMEOUT_MS; Timeout > 0; Timeout--) {
    if (((Nct6687dEcRead (EcBase, FAN_ENGINE_STS_REG) & FAN_CFG_PHASE) == 0) &&
        ((Nct6687dEcRead (EcBase, FAN_CFG_CTRL_REG) & FAN_CFG_REQUEST) == 0))
    {
      break;
    }

    gBS->Stall (1000);
  }

  if (Timeout == 0) {
    DEBUG ((DEBUG_WARN, "NCT6687D: timeout waiting for EC to leave config phase\n"));
    return FALSE;
  }

  Nct6687dEcWrite (EcBase, FAN_CFG_CTRL_REG, FAN_CFG_REQUEST);

  // Wait until EC unlocks the register set
  for (Timeout = EC_HANDSHAKE_TIMEOUT_MS; Timeout > 0; Timeout--) {
    if ((Nct6687dEcRead (EcBase, FAN_ENGINE_STS_REG) & FAN_CFG_LOCK) == 0) {
      return TRUE;
    }

    gBS->Stall (1000);
  }

  DEBUG ((DEBUG_WARN, "NCT6687D: timeout waiting for EC to unlock fan registers\n"));
  return FALSE;
}

/**
  Tell the EC firmware the configuration is done and wait for it to
  validate and lock the register set. Mirrors
  lock_fan_register_set_and_check() in coreboot.
**/
STATIC
EFI_STATUS
LockFanRegisterSetAndCheck (
  IN UINT16  EcBase
  )
{
  UINT8  Status;
  UINTN  Timeout;

  Status = Nct6687dEcRead (EcBase, FAN_ENGINE_STS_REG);
  if (((Status & FAN_CFG_LOCK) != 0) || ((Status & FAN_CFG_PHASE) == 0)) {
    return EFI_SUCCESS;
  }

  Nct6687dEcWrite (EcBase, FAN_CFG_CTRL_REG, FAN_CFG_DONE);

  for (Timeout = EC_HANDSHAKE_TIMEOUT_MS; Timeout > 0; Timeout--) {
    Status = Nct6687dEcRead (EcBase, FAN_ENGINE_STS_REG);
    if ((Status & FAN_CFG_CHECK_DONE) != 0) {
      break;
    }

    gBS->Stall (1000);
  }

  if (Timeout == 0) {
    DEBUG ((DEBUG_WARN, "NCT6687D: timeout waiting for configuration check\n"));
    return EFI_TIMEOUT;
  }

  if ((Status & FAN_CFG_INVALID) != 0) {
    DEBUG ((
      DEBUG_ERROR,
      "NCT6687D: EC rejected fan configuration, error code 0x%02x\n",
      Nct6687dEcRead (EcBase, FAN_LAST_ERROR_CODE_REG)
      ));
    return EFI_DEVICE_ERROR;
  }

  if ((Status & FAN_CFG_LOCK) == 0) {
    DEBUG ((DEBUG_WARN, "NCT6687D: fan configuration registers did not lock\n"));
  }

  return EFI_SUCCESS;
}

/**
  Validate fan settings the same way coreboot validates Smart Fan IV
  configuration (smart_fan_config_check()).
**/
BOOLEAN
Nct6687dFanSettingsValid (
  IN CONST NCT6687D_BOARD_PROFILE  *Board,
  IN CONST NCT6687D_FAN_SETTINGS   *Settings
  )
{
  UINTN  Index;

  if ((Settings->Mode != NCT6687D_FAN_MODE_CURVE) &&
      (Settings->Mode != NCT6687D_FAN_MODE_MANUAL))
  {
    return FALSE;
  }

  if (Settings->ManualDuty > 100) {
    return FALSE;
  }

  if (Settings->TempSource >= Board->NumTemps) {
    return FALSE;
  }

  for (Index = 0; Index < NCT6687D_HWM_CURVE_POINTS; Index++) {
    if ((Settings->Temp[Index] > 127) || (Settings->Duty[Index] > 100)) {
      return FALSE;
    }

    if (Index > 0) {
      if ((Settings->Temp[Index] < Settings->Temp[Index - 1]) ||
          (Settings->Duty[Index] < Settings->Duty[Index - 1]))
      {
        return FALSE;
      }
    }
  }

  return TRUE;
}

VOID
Nct6687dGetDefaultConfig (
  IN  CONST NCT6687D_BOARD_PROFILE  *Board,
  OUT NCT6687D_HWM_CONFIG           *Config
  )
{
  UINTN                       Index;
  CONST NCT6687D_FAN_PROFILE  *Fan;

  ZeroMem (Config, sizeof (*Config));
  Config->Version = NCT6687D_HWM_CONFIG_VERSION;
  Config->BoardId = Board->BoardId;

  for (Index = 0; Index < Board->NumFans; Index++) {
    Fan                               = &Board->Fans[Index];
    Config->Fan[Index].Mode           = NCT6687D_FAN_MODE_CURVE;
    Config->Fan[Index].ManualDuty     = 100;
    Config->Fan[Index].TempSource     = Fan->TempSource;
    CopyMem (Config->Fan[Index].Temp, Fan->Temp, sizeof (Fan->Temp));
    CopyMem (Config->Fan[Index].Duty, Fan->Duty, sizeof (Fan->Duty));
  }
}

/**
  Program one fan channel. Pin routing, smart tracking, critical temperature
  and the other auxiliary features stay as coreboot configured them.

  @param EcBase    EC I/O base.
  @param Board     Board profile.
  @param FanIndex  0-based fan channel.
  @param Settings  Validated fan settings.
**/
EFI_STATUS
Nct6687dApplyFanSettings (
  IN UINT16                        EcBase,
  IN CONST NCT6687D_BOARD_PROFILE  *Board,
  IN UINTN                         FanIndex,
  IN CONST NCT6687D_FAN_SETTINGS   *Settings
  )
{
  UINT8   Fan;
  UINT8   Level;
  UINT8   Byte;
  UINT32  TempSrcMask;

  if ((FanIndex >= Board->NumFans) || !Nct6687dFanSettingsValid (Board, Settings)) {
    return EFI_INVALID_PARAMETER;
  }

  Fan = (UINT8)(FanIndex + 1);

  if (!UnlockFanRegisterSet (EcBase)) {
    return EFI_TIMEOUT;
  }

  if (Settings->Mode == NCT6687D_FAN_MODE_CURVE) {
    //
    // Main temperature zone: a 32-bit mask of monitor slots, written MSB
    // first. coreboot's temp_src = { 1, 0, 0, 0 } selects slot 0.
    //
    TempSrcMask = 1U << Board->Temps[Settings->TempSource].Slot;
    for (Byte = 0; Byte < 4; Byte++) {
      Nct6687dEcWrite (
        EcBase,
        FAN_MTZ_DCS_DATA_REG (3 - Byte, Fan),
        (UINT8)(TempSrcMask >> (8 * Byte))
        );
    }

    for (Level = 0; Level < NCT6687D_HWM_CURVE_POINTS; Level++) {
      Nct6687dEcWrite (EcBase, FAN_SF4_TEMP_LVL_REG (Fan, Level), Settings->Temp[Level]);
      Nct6687dEcWrite (EcBase, FAN_SF4_PWM_RPM_LVL_HI_REG (Fan, Level), 0);
      Nct6687dEcWrite (
        EcBase,
        FAN_SF4_PWM_RPM_LVL_LO_REG (Fan, Level),
        FAN_PWM_PERCENT_TO_HEX (Settings->Duty[Level])
        );
    }

    // Curve points are PWM duty cycles, not RPM
    EcAndOr (EcBase, FAN_FUNCTION_CTRL (Fan), (UINT8) ~FAN_FUN_UNIT_RPM, 0);
    EcAndOr (EcBase, FAN_MODE_SEL_REG (Fan), (UINT8) ~FAN_MODE_SEL_MASK, FAN_MODE_SMART_FAN_IV);
    EcAndOr (EcBase, FAN_MANUAL_EN_REG (Fan), (UINT8) ~FAN_MANUAL_EN (Fan), 0);
  } else {
    EcAndOr (EcBase, FAN_FUNCTION_CTRL (Fan), (UINT8) ~FAN_FUN_UNIT_RPM, 0);
    Nct6687dEcWrite (EcBase, FAN_MANUAL_VALUE_REG (Fan), FAN_PWM_PERCENT_TO_HEX (Settings->ManualDuty));
    EcAndOr (EcBase, FAN_MODE_SEL_REG (Fan), (UINT8) ~FAN_MODE_SEL_MASK, FAN_MODE_MANUAL);
    EcAndOr (EcBase, FAN_MANUAL_EN_REG (Fan), 0xFF, FAN_MANUAL_EN (Fan));
  }

  EcAndOr (EcBase, FAN_CHANNEL_EN_REG (Fan), 0xFF, FAN_CHANNEL_EN (Fan));

  return LockFanRegisterSetAndCheck (EcBase);
}

/**
  Check whether the EC already runs a fan with the given settings, e.g.
  because coreboot applied them from the configuration variable.

  @param EcBase    EC I/O base.
  @param Board     Board profile.
  @param FanIndex  0-based fan channel.
  @param Settings  Fan settings, TempSource being a board temperature index.
**/
BOOLEAN
Nct6687dFanSettingsMatch (
  IN UINT16                        EcBase,
  IN CONST NCT6687D_BOARD_PROFILE  *Board,
  IN UINTN                         FanIndex,
  IN CONST NCT6687D_FAN_SETTINGS   *Settings
  )
{
  UINT8   Fan;
  UINT8   Mode;
  UINT8   Level;
  UINT8   Byte;
  UINT32  TempSrcMask;
  BOOLEAN Manual;

  if (FanIndex >= Board->NumFans) {
    return FALSE;
  }

  Fan    = (UINT8)(FanIndex + 1);
  Mode   = Nct6687dEcRead (EcBase, FAN_MODE_SEL_REG (Fan)) & FAN_MODE_SEL_MASK;
  Manual = (Nct6687dEcRead (EcBase, FAN_MANUAL_EN_REG (Fan)) & FAN_MANUAL_EN (Fan)) != 0;

  if ((Nct6687dEcRead (EcBase, FAN_FUNCTION_CTRL (Fan)) & FAN_FUN_UNIT_RPM) != 0) {
    return FALSE;
  }

  if (Settings->Mode == NCT6687D_FAN_MODE_MANUAL) {
    return (Mode == FAN_MODE_MANUAL) && Manual &&
           (Nct6687dEcRead (EcBase, FAN_MANUAL_VALUE_REG (Fan)) ==
            FAN_PWM_PERCENT_TO_HEX (Settings->ManualDuty));
  }

  if ((Mode != FAN_MODE_SMART_FAN_IV) || Manual) {
    return FALSE;
  }

  TempSrcMask = 1U << Board->Temps[Settings->TempSource].Slot;
  for (Byte = 0; Byte < 4; Byte++) {
    if (Nct6687dEcRead (EcBase, FAN_MTZ_DCS_DATA_REG (3 - Byte, Fan)) !=
        (UINT8)(TempSrcMask >> (8 * Byte)))
    {
      return FALSE;
    }
  }

  for (Level = 0; Level < NCT6687D_HWM_CURVE_POINTS; Level++) {
    if ((Nct6687dEcRead (EcBase, FAN_SF4_TEMP_LVL_REG (Fan, Level)) != Settings->Temp[Level]) ||
        (Nct6687dEcRead (EcBase, FAN_SF4_PWM_RPM_LVL_HI_REG (Fan, Level)) != 0) ||
        (Nct6687dEcRead (EcBase, FAN_SF4_PWM_RPM_LVL_LO_REG (Fan, Level)) !=
         FAN_PWM_PERCENT_TO_HEX (Settings->Duty[Level])))
    {
      return FALSE;
    }
  }

  return TRUE;
}

/**
  Temperature in whole degrees Celsius. Negative values (open thermistors
  and the like) are reported as 0.
**/
UINT16
Nct6687dReadTemperature (
  IN UINT16                         EcBase,
  IN CONST NCT6687D_SENSOR_PROFILE  *Sensor
  )
{
  INT8  Value;

  // High byte is the integer part, bit 7 of the low byte is a 0.5 step
  Value = (INT8)Nct6687dEcRead (EcBase, SENSOR_READ_HI_REG (Sensor->Slot));

  return (Value < 0) ? 0 : (UINT16)Value;
}

/**
  Voltage in millivolts, after compensating the board voltage divider.
**/
UINT16
Nct6687dReadVoltage (
  IN UINT16                         EcBase,
  IN CONST NCT6687D_SENSOR_PROFILE  *Sensor
  )
{
  UINT32  Raw;

  // 12-bit ADC value with 1 mV resolution: HI[7:0] << 4 | LO[7:4]
  Raw = ((UINT32)Nct6687dEcRead (EcBase, SENSOR_READ_HI_REG (Sensor->Slot)) << 4) |
        (Nct6687dEcRead (EcBase, SENSOR_READ_LO_REG (Sensor->Slot)) >> 4);

  return (UINT16)MIN (Raw * Sensor->Multiplier, MAX_UINT16);
}

UINT16
Nct6687dReadFanRpm (
  IN UINT16  EcBase,
  IN UINTN   FanIndex
  )
{
  UINT8  Fan;

  Fan = (UINT8)(FanIndex + 1);
  return (UINT16)((Nct6687dEcRead (EcBase, FAN_RPM_READ_HI_REG (Fan)) << 8) |
                  Nct6687dEcRead (EcBase, FAN_RPM_READ_LO_REG (Fan)));
}

UINT8
Nct6687dReadFanDuty (
  IN UINT16  EcBase,
  IN UINTN   FanIndex
  )
{
  UINT8  Fan;

  Fan = (UINT8)(FanIndex + 1);
  return FAN_PWM_HEX_TO_PERCENT (Nct6687dEcRead (EcBase, FAN_DUTY_REG (Fan)));
}
