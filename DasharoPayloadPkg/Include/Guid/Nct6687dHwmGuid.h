/** @file
  Definitions shared between the NCT6687D hardware monitor driver and its VFR.

  Copyright (c) 2026, 3mdeb Sp. z o.o. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#ifndef NCT6687D_HWM_GUID_H_
#define NCT6687D_HWM_GUID_H_

#define NCT6687D_HWM_FORMSET_GUID \
  { 0x8a5b3c71, 0x4e2d, 0x4f96, { 0xb1, 0x0c, 0x6d, 0x3e, 0x52, 0xa9, 0x7f, 0x14 } }

//
// Name of the non-volatile UEFI variable holding the user fan configuration
// and of the HII buffer varstore used by the setup form.
//
#define NCT6687D_HWM_CONFIG_VAR       L"Nct6687dHwmConfig"
#define NCT6687D_HWM_VARSTORE_NAME    L"HwmData"  // must match the VFR varstore name

#define NCT6687D_HWM_CONFIG_VERSION   1

//
// Limits of what the setup form can show. The chip has 10 fan channels, but
// none of the supported boards uses more than 8 of them.
//
#define NCT6687D_HWM_MAX_FANS         8
#define NCT6687D_HWM_MAX_TEMPS        8
#define NCT6687D_HWM_MAX_VOLTS        14
#define NCT6687D_HWM_CURVE_POINTS     7

#define NCT6687D_FAN_MODE_CURVE       0
#define NCT6687D_FAN_MODE_MANUAL      1

//
// Form and question IDs.
//
#define NCT6687D_HWM_FORM_MAIN        0x0001
#define NCT6687D_HWM_FORM_SENSORS     0x0002
#define NCT6687D_HWM_FORM_FAN_BASE    0x0010  // + fan index

//
// Fan configuration questions are interactive so that the driver can supply
// board specific defaults. Question ID = BASE + fan * STRIDE + field. The VFR
// builds these IDs (and the fan form IDs) by token pasting, keep in sync.
//
#define NCT6687D_QID_FAN_BASE         0x1000
#define NCT6687D_QID_FAN_STRIDE       0x100
#define NCT6687D_QID_FIELD_MODE       0x00
#define NCT6687D_QID_FIELD_MANUAL     0x01
#define NCT6687D_QID_FIELD_TEMP_SRC   0x02
#define NCT6687D_QID_FIELD_TEMP0      0x03  // .. 0x09
#define NCT6687D_QID_FIELD_DUTY0      0x0A  // .. 0x10
#define NCT6687D_QID_FAN_LAST         (NCT6687D_QID_FAN_BASE + NCT6687D_HWM_MAX_FANS * NCT6687D_QID_FAN_STRIDE - 1)

//
// Live readings have no storage, their values are provided by the driver
// through EFI_BROWSER_ACTION_RETRIEVE callbacks (question ID = BASE + index).
//
#define NCT6687D_QID_TEMP_BASE        0x2000
#define NCT6687D_QID_FAN_RPM_BASE     0x2100
#define NCT6687D_QID_FAN_DUTY_BASE    0x2200
#define NCT6687D_QID_VOLT_BASE        0x2300
//
// The same fan readings shown on the fan control forms. Question IDs must be
// unique within the formset, hence separate ranges.
//
#define NCT6687D_QID_CTRL_FAN_RPM_BASE   0x2400
#define NCT6687D_QID_CTRL_FAN_DUTY_BASE  0x2500

#pragma pack(push, 1)

typedef struct {
  UINT8    Mode;                                 // NCT6687D_FAN_MODE_*
  UINT8    ManualDuty;                           // percent
  //
  // In the NCT6687D_HWM_CONFIG_VAR variable: the EC monitor slot (0-31) of
  // the temperature driving the curve, so that coreboot can use it without
  // knowing the board profiles. In the HII form data: index into the board
  // temperature list.
  //
  UINT8    TempSource;
  UINT8    Temp[NCT6687D_HWM_CURVE_POINTS];      // degrees Celsius
  UINT8    Duty[NCT6687D_HWM_CURVE_POINTS];      // percent
} NCT6687D_FAN_SETTINGS;

//
// Content of the NCT6687D_HWM_CONFIG_VAR variable. coreboot reads it
// (struct nct6687d_hwm_cfg in src/vendorcode/dasharo/include/dasharo/options.h)
// and applies it when initializing the EC on every boot and S3 resume, so
// keep both definitions in sync and bump the version on layout changes.
//
typedef struct {
  UINT8                    Version;
  UINT8                    BoardId;
  NCT6687D_FAN_SETTINGS    Fan[NCT6687D_HWM_MAX_FANS];
} NCT6687D_HWM_CONFIG;

//
// Layout of the HII buffer varstore. Only Config is writable, the *Present
// arrays describe the detected board profile and hide unused entries.
//
typedef struct {
  NCT6687D_HWM_CONFIG    Config;
  UINT8                  FanPresent[NCT6687D_HWM_MAX_FANS];
  UINT8                  TempPresent[NCT6687D_HWM_MAX_TEMPS];
  UINT8                  VoltPresent[NCT6687D_HWM_MAX_VOLTS];
} NCT6687D_HWM_FORM_DATA;

#pragma pack(pop)

#endif
