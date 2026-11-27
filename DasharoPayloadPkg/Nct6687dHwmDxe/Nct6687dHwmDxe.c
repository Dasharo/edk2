/** @file
  Hardware monitor and fan control setup page for boards with the Nuvoton
  NCT6687D Super I/O.

  The board is identified through SMBIOS. The fan settings changed in setup
  are kept in a non-volatile variable, which coreboot reads and applies when
  it initializes the EC (also on S3 resume). This driver applies changes
  immediately on save and re-programs fans that coreboot left with different
  settings.

  Copyright (c) 2026, 3mdeb Sp. z o.o. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Uefi.h>
#include <IndustryStandard/SmBios.h>
#include <Protocol/HiiConfigAccess.h>
#include <Protocol/HiiConfigRouting.h>
#include <Protocol/Smbios.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/HiiLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiDriverEntryPoint.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include "Nct6687dHwm.h"

typedef struct {
  VENDOR_DEVICE_PATH          VendorDevicePath;
  EFI_DEVICE_PATH_PROTOCOL    End;
} HII_VENDOR_DEVICE_PATH;

extern UINT8  Nct6687dHwmVfrBin[];
extern UINT8  Nct6687dHwmDxeStrings[];

STATIC EFI_GUID  mFormsetGuid    = NCT6687D_HWM_FORMSET_GUID;
STATIC CHAR16    mVarStoreName[] = NCT6687D_HWM_VARSTORE_NAME;

STATIC EFI_HANDLE                       mDriverHandle = NULL;
STATIC EFI_HII_HANDLE                   mHiiHandle    = NULL;
STATIC EFI_HII_CONFIG_ROUTING_PROTOCOL  *mHiiConfigRouting;
STATIC CONST NCT6687D_BOARD_PROFILE     *mBoard;
STATIC UINT16                           mEcBase;
STATIC NCT6687D_HWM_CONFIG              mDefaults;
STATIC NCT6687D_HWM_FORM_DATA           mFormData;

STATIC CONST EFI_STRING_ID  mFanNameStr[NCT6687D_HWM_MAX_FANS] = {
  STRING_TOKEN (STR_FAN_NAME_0), STRING_TOKEN (STR_FAN_NAME_1),
  STRING_TOKEN (STR_FAN_NAME_2), STRING_TOKEN (STR_FAN_NAME_3),
  STRING_TOKEN (STR_FAN_NAME_4), STRING_TOKEN (STR_FAN_NAME_5),
  STRING_TOKEN (STR_FAN_NAME_6), STRING_TOKEN (STR_FAN_NAME_7),
};

STATIC CONST EFI_STRING_ID  mTempNameStr[NCT6687D_HWM_MAX_TEMPS] = {
  STRING_TOKEN (STR_TEMP_NAME_0), STRING_TOKEN (STR_TEMP_NAME_1),
  STRING_TOKEN (STR_TEMP_NAME_2), STRING_TOKEN (STR_TEMP_NAME_3),
  STRING_TOKEN (STR_TEMP_NAME_4), STRING_TOKEN (STR_TEMP_NAME_5),
  STRING_TOKEN (STR_TEMP_NAME_6), STRING_TOKEN (STR_TEMP_NAME_7),
};

STATIC CONST EFI_STRING_ID  mVoltNameStr[NCT6687D_HWM_MAX_VOLTS] = {
  STRING_TOKEN (STR_VOLT_NAME_0),  STRING_TOKEN (STR_VOLT_NAME_1),
  STRING_TOKEN (STR_VOLT_NAME_2),  STRING_TOKEN (STR_VOLT_NAME_3),
  STRING_TOKEN (STR_VOLT_NAME_4),  STRING_TOKEN (STR_VOLT_NAME_5),
  STRING_TOKEN (STR_VOLT_NAME_6),  STRING_TOKEN (STR_VOLT_NAME_7),
  STRING_TOKEN (STR_VOLT_NAME_8),  STRING_TOKEN (STR_VOLT_NAME_9),
  STRING_TOKEN (STR_VOLT_NAME_10), STRING_TOKEN (STR_VOLT_NAME_11),
  STRING_TOKEN (STR_VOLT_NAME_12), STRING_TOKEN (STR_VOLT_NAME_13),
};

STATIC HII_VENDOR_DEVICE_PATH  mVendorDevicePath = {
  {
    {
      HARDWARE_DEVICE_PATH,
      HW_VENDOR_DP,
      {
        (UINT8)(sizeof (VENDOR_DEVICE_PATH)),
        (UINT8)((sizeof (VENDOR_DEVICE_PATH)) >> 8)
      }
    },
    NCT6687D_HWM_FORMSET_GUID
  },
  {
    END_DEVICE_PATH_TYPE,
    END_ENTIRE_DEVICE_PATH_SUBTYPE,
    {
      (UINT8)(END_DEVICE_PATH_LENGTH),
      (UINT8)((END_DEVICE_PATH_LENGTH) >> 8)
    }
  }
};

/**
  Return string number StringNumber of an SMBIOS record or NULL.
**/
STATIC
CONST CHAR8 *
SmbiosGetString (
  IN CONST EFI_SMBIOS_TABLE_HEADER  *Record,
  IN SMBIOS_TABLE_STRING            StringNumber
  )
{
  CONST CHAR8  *String;

  if (StringNumber == 0) {
    return NULL;
  }

  String = (CONST CHAR8 *)Record + Record->Length;
  while (--StringNumber != 0) {
    String += AsciiStrLen (String) + 1;
    if (*String == '\0') {
      return NULL;
    }
  }

  return String;
}

/**
  Get the product name from the first SMBIOS record of the given type
  (1 - system, 2 - baseboard).
**/
STATIC
CONST CHAR8 *
SmbiosGetProductName (
  IN EFI_SMBIOS_PROTOCOL  *Smbios,
  IN EFI_SMBIOS_TYPE      Type
  )
{
  EFI_STATUS               Status;
  EFI_SMBIOS_HANDLE        Handle;
  EFI_SMBIOS_TABLE_HEADER  *Record;

  Handle = SMBIOS_HANDLE_PI_RESERVED;
  Status = Smbios->GetNext (Smbios, &Handle, &Type, &Record, NULL);
  if (EFI_ERROR (Status)) {
    return NULL;
  }

  if (Type == EFI_SMBIOS_TYPE_SYSTEM_INFORMATION) {
    return SmbiosGetString (Record, ((SMBIOS_TABLE_TYPE1 *)Record)->ProductName);
  }

  return SmbiosGetString (Record, ((SMBIOS_TABLE_TYPE2 *)Record)->ProductName);
}

/**
  Find the board profile matching the SMBIOS baseboard (or system) product
  name, e.g. "PRO Z690-A WIFI DDR4(MS-7D25)" or "MS-7D25".

  @param[out] BoardName  SMBIOS product name that matched.
**/
STATIC
CONST NCT6687D_BOARD_PROFILE *
DetectBoard (
  OUT CONST CHAR8  **BoardName
  )
{
  EFI_STATUS           Status;
  EFI_SMBIOS_PROTOCOL  *Smbios;
  CONST CHAR8          *Names[2];
  UINTN                NameIdx;
  UINTN                Index;

  Status = gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios);
  if (EFI_ERROR (Status)) {
    return NULL;
  }

  Names[0] = SmbiosGetProductName (Smbios, EFI_SMBIOS_TYPE_BASEBOARD_INFORMATION);
  Names[1] = SmbiosGetProductName (Smbios, EFI_SMBIOS_TYPE_SYSTEM_INFORMATION);

  for (NameIdx = 0; NameIdx < ARRAY_SIZE (Names); NameIdx++) {
    if (Names[NameIdx] == NULL) {
      continue;
    }

    for (Index = 0; Index < gNct6687dBoardProfileCount; Index++) {
      if (AsciiStrStr (Names[NameIdx], gNct6687dBoardProfiles[Index].SmbiosMatch) != NULL) {
        *BoardName = Names[NameIdx];
        return &gNct6687dBoardProfiles[Index];
      }
    }
  }

  return NULL;
}

/**
  Store the configuration in the variable. The variable keeps the monitor
  slot of the temperature source instead of the board temperature index,
  so that coreboot can apply it without the board profiles.
**/
STATIC
EFI_STATUS
StoreConfig (
  IN CONST NCT6687D_HWM_CONFIG  *Config
  )
{
  NCT6687D_HWM_CONFIG  VarConfig;
  UINTN                Index;

  CopyMem (&VarConfig, Config, sizeof (VarConfig));
  for (Index = 0; Index < mBoard->NumFans; Index++) {
    VarConfig.Fan[Index].TempSource = mBoard->Temps[Config->Fan[Index].TempSource].Slot;
  }

  return gRT->SetVariable (
                NCT6687D_HWM_CONFIG_VAR,
                &mFormsetGuid,
                EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS,
                sizeof (VarConfig),
                &VarConfig
                );
}

/**
  Translate a monitor slot from the variable to a board temperature index.
**/
STATIC
BOOLEAN
TempSlotToIndex (
  IN  UINT8  Slot,
  OUT UINT8  *Index
  )
{
  UINT8  Temp;

  for (Temp = 0; Temp < mBoard->NumTemps; Temp++) {
    if (mBoard->Temps[Temp].Slot == Slot) {
      *Index = Temp;
      return TRUE;
    }
  }

  return FALSE;
}

/**
  Load the user configuration. Falls back to (and stores) the board
  defaults if the variable is missing, from a different board or invalid.
**/
STATIC
VOID
LoadConfig (
  OUT NCT6687D_HWM_CONFIG  *Config
  )
{
  EFI_STATUS  Status;
  UINTN       Size;
  UINTN       Index;
  BOOLEAN     Valid;

  Size   = sizeof (*Config);
  Status = gRT->GetVariable (NCT6687D_HWM_CONFIG_VAR, &mFormsetGuid, NULL, &Size, Config);

  Valid = !EFI_ERROR (Status) &&
          (Size == sizeof (*Config)) &&
          (Config->Version == NCT6687D_HWM_CONFIG_VERSION) &&
          (Config->BoardId == mBoard->BoardId);

  for (Index = 0; Valid && Index < mBoard->NumFans; Index++) {
    Valid = TempSlotToIndex (Config->Fan[Index].TempSource, &Config->Fan[Index].TempSource) &&
            Nct6687dFanSettingsValid (mBoard, &Config->Fan[Index]);
  }

  if (Valid) {
    //
    // Entries of fans not present on the board are irrelevant, keep them
    // equal to the defaults.
    //
    for (Index = mBoard->NumFans; Index < NCT6687D_HWM_MAX_FANS; Index++) {
      CopyMem (&Config->Fan[Index], &mDefaults.Fan[Index], sizeof (Config->Fan[Index]));
    }

    return;
  }

  if (Status != EFI_NOT_FOUND) {
    DEBUG ((DEBUG_WARN, "NCT6687D: invalid %s variable, restoring defaults\n", NCT6687D_HWM_CONFIG_VAR));
  }

  CopyMem (Config, &mDefaults, sizeof (*Config));
  Status = StoreConfig (Config);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "NCT6687D: failed to store default configuration: %r\n", Status));
  }
}

/**
  coreboot applies the configuration variable when it initializes the EC.
  Program only the fans that do not run with the expected settings, e.g.
  when the variable store was not available to coreboot or the coreboot
  build predates this feature.
**/
STATIC
VOID
ApplyMismatchedFans (
  IN CONST NCT6687D_HWM_CONFIG  *Config
  )
{
  EFI_STATUS  Status;
  UINTN       Index;

  for (Index = 0; Index < mBoard->NumFans; Index++) {
    if (Nct6687dFanSettingsMatch (mEcBase, mBoard, Index, &Config->Fan[Index])) {
      continue;
    }

    DEBUG ((DEBUG_INFO, "NCT6687D: %s does not match the saved settings, programming\n", mBoard->Fans[Index].Label));
    Status = Nct6687dApplyFanSettings (mEcBase, mBoard, Index, &Config->Fan[Index]);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "NCT6687D: failed to program %s: %r\n", mBoard->Fans[Index].Label, Status));
    }
  }
}

/**
  Program fans whose settings differ from Reference (the previously saved
  configuration).
**/
STATIC
EFI_STATUS
ApplyChangedFans (
  IN CONST NCT6687D_HWM_CONFIG  *Config,
  IN CONST NCT6687D_HWM_CONFIG  *Reference
  )
{
  EFI_STATUS  Status;
  EFI_STATUS  Result;
  UINTN       Index;

  Result = EFI_SUCCESS;
  for (Index = 0; Index < mBoard->NumFans; Index++) {
    if (CompareMem (&Config->Fan[Index], &Reference->Fan[Index], sizeof (Config->Fan[Index])) == 0) {
      continue;
    }

    DEBUG ((DEBUG_INFO, "NCT6687D: programming %s\n", mBoard->Fans[Index].Label));
    Status = Nct6687dApplyFanSettings (mEcBase, mBoard, Index, &Config->Fan[Index]);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "NCT6687D: failed to program %s: %r\n", mBoard->Fans[Index].Label, Status));
      Result = Status;
    }
  }

  return Result;
}

/**
  Value of a fan configuration question by its question ID.
**/
STATIC
UINT8 *
FanQuestionField (
  IN NCT6687D_HWM_CONFIG  *Config,
  IN EFI_QUESTION_ID      QuestionId
  )
{
  UINTN                  Fan;
  UINTN                  Field;
  NCT6687D_FAN_SETTINGS  *Settings;

  if ((QuestionId < NCT6687D_QID_FAN_BASE) || (QuestionId > NCT6687D_QID_FAN_LAST)) {
    return NULL;
  }

  Fan   = (QuestionId - NCT6687D_QID_FAN_BASE) / NCT6687D_QID_FAN_STRIDE;
  Field = (QuestionId - NCT6687D_QID_FAN_BASE) % NCT6687D_QID_FAN_STRIDE;
  if (Fan >= mBoard->NumFans) {
    return NULL;
  }

  Settings = &Config->Fan[Fan];
  if (Field == NCT6687D_QID_FIELD_MODE) {
    return &Settings->Mode;
  } else if (Field == NCT6687D_QID_FIELD_MANUAL) {
    return &Settings->ManualDuty;
  } else if (Field == NCT6687D_QID_FIELD_TEMP_SRC) {
    return &Settings->TempSource;
  } else if ((Field >= NCT6687D_QID_FIELD_TEMP0) &&
             (Field < NCT6687D_QID_FIELD_TEMP0 + NCT6687D_HWM_CURVE_POINTS))
  {
    return &Settings->Temp[Field - NCT6687D_QID_FIELD_TEMP0];
  } else if ((Field >= NCT6687D_QID_FIELD_DUTY0) &&
             (Field < NCT6687D_QID_FIELD_DUTY0 + NCT6687D_HWM_CURVE_POINTS))
  {
    return &Settings->Duty[Field - NCT6687D_QID_FIELD_DUTY0];
  }

  return NULL;
}

/**
  Read the live value of a sensor question.
**/
STATIC
EFI_STATUS
ReadSensorQuestion (
  IN  EFI_QUESTION_ID  QuestionId,
  OUT UINT16           *Value
  )
{
  UINTN  Index;

  if ((QuestionId >= NCT6687D_QID_TEMP_BASE) &&
      (QuestionId < NCT6687D_QID_TEMP_BASE + mBoard->NumTemps))
  {
    Index  = QuestionId - NCT6687D_QID_TEMP_BASE;
    *Value = Nct6687dReadTemperature (mEcBase, &mBoard->Temps[Index]);
  } else if ((QuestionId >= NCT6687D_QID_FAN_RPM_BASE) &&
             (QuestionId < NCT6687D_QID_FAN_RPM_BASE + mBoard->NumFans))
  {
    *Value = Nct6687dReadFanRpm (mEcBase, QuestionId - NCT6687D_QID_FAN_RPM_BASE);
  } else if ((QuestionId >= NCT6687D_QID_CTRL_FAN_RPM_BASE) &&
             (QuestionId < NCT6687D_QID_CTRL_FAN_RPM_BASE + mBoard->NumFans))
  {
    *Value = Nct6687dReadFanRpm (mEcBase, QuestionId - NCT6687D_QID_CTRL_FAN_RPM_BASE);
  } else if ((QuestionId >= NCT6687D_QID_FAN_DUTY_BASE) &&
             (QuestionId < NCT6687D_QID_FAN_DUTY_BASE + mBoard->NumFans))
  {
    *Value = Nct6687dReadFanDuty (mEcBase, QuestionId - NCT6687D_QID_FAN_DUTY_BASE);
  } else if ((QuestionId >= NCT6687D_QID_CTRL_FAN_DUTY_BASE) &&
             (QuestionId < NCT6687D_QID_CTRL_FAN_DUTY_BASE + mBoard->NumFans))
  {
    *Value = Nct6687dReadFanDuty (mEcBase, QuestionId - NCT6687D_QID_CTRL_FAN_DUTY_BASE);
  } else if ((QuestionId >= NCT6687D_QID_VOLT_BASE) &&
             (QuestionId < NCT6687D_QID_VOLT_BASE + mBoard->NumVolts))
  {
    Index  = QuestionId - NCT6687D_QID_VOLT_BASE;
    *Value = Nct6687dReadVoltage (mEcBase, &mBoard->Volts[Index]);
  } else {
    return EFI_NOT_FOUND;
  }

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
Nct6687dHwmExtractConfig (
  IN  CONST EFI_HII_CONFIG_ACCESS_PROTOCOL  *This,
  IN  CONST EFI_STRING                      Request,
  OUT EFI_STRING                            *Progress,
  OUT EFI_STRING                            *Results
  )
{
  EFI_STATUS  Status;
  EFI_STRING  ConfigRequestHdr;
  EFI_STRING  ConfigRequest;
  UINTN       Size;

  if ((Progress == NULL) || (Results == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  *Progress = Request;
  if ((Request != NULL) && !HiiIsConfigHdrMatch (Request, &mFormsetGuid, mVarStoreName)) {
    return EFI_NOT_FOUND;
  }

  ConfigRequest = Request;
  if ((Request == NULL) || (StrStr (Request, L"OFFSET") == NULL)) {
    //
    // No request element, construct a request for the whole varstore.
    //
    ConfigRequestHdr = HiiConstructConfigHdr (&mFormsetGuid, mVarStoreName, mDriverHandle);
    if (ConfigRequestHdr == NULL) {
      return EFI_OUT_OF_RESOURCES;
    }

    Size          = (StrLen (ConfigRequestHdr) + 32 + 1) * sizeof (CHAR16);
    ConfigRequest = AllocateZeroPool (Size);
    if (ConfigRequest == NULL) {
      FreePool (ConfigRequestHdr);
      return EFI_OUT_OF_RESOURCES;
    }

    UnicodeSPrint (
      ConfigRequest,
      Size,
      L"%s&OFFSET=0&WIDTH=%016LX",
      ConfigRequestHdr,
      (UINT64)sizeof (mFormData)
      );
    FreePool (ConfigRequestHdr);
  }

  Status = mHiiConfigRouting->BlockToConfig (
                                mHiiConfigRouting,
                                ConfigRequest,
                                (CONST UINT8 *)&mFormData,
                                sizeof (mFormData),
                                Results,
                                Progress
                                );

  if (ConfigRequest != Request) {
    FreePool (ConfigRequest);
  }

  if ((Request != NULL) && (StrStr (Request, L"OFFSET") == NULL)) {
    *Progress = Request + StrLen (Request);
  }

  return Status;
}

EFI_STATUS
EFIAPI
Nct6687dHwmRouteConfig (
  IN  CONST EFI_HII_CONFIG_ACCESS_PROTOCOL  *This,
  IN  CONST EFI_STRING                      Configuration,
  OUT EFI_STRING                            *Progress
  )
{
  EFI_STATUS              Status;
  NCT6687D_HWM_FORM_DATA  NewData;
  UINTN                   Size;
  UINTN                   Index;

  if ((Configuration == NULL) || (Progress == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  *Progress = Configuration;
  if (!HiiIsConfigHdrMatch (Configuration, &mFormsetGuid, mVarStoreName)) {
    return EFI_NOT_FOUND;
  }

  //
  // Start from the current data, the configuration may be partial.
  //
  CopyMem (&NewData, &mFormData, sizeof (NewData));
  Size   = sizeof (NewData);
  Status = mHiiConfigRouting->ConfigToBlock (
                                mHiiConfigRouting,
                                Configuration,
                                (UINT8 *)&NewData,
                                &Size,
                                Progress
                                );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Only the fan settings of the present fans are writable.
  //
  NewData.Config.Version = NCT6687D_HWM_CONFIG_VERSION;
  NewData.Config.BoardId = mBoard->BoardId;
  for (Index = 0; Index < NCT6687D_HWM_MAX_FANS; Index++) {
    if (Index >= mBoard->NumFans) {
      CopyMem (&NewData.Config.Fan[Index], &mDefaults.Fan[Index], sizeof (NewData.Config.Fan[Index]));
    } else if (!Nct6687dFanSettingsValid (mBoard, &NewData.Config.Fan[Index])) {
      DEBUG ((DEBUG_ERROR, "NCT6687D: rejecting invalid settings for %s\n", mBoard->Fans[Index].Label));
      return EFI_INVALID_PARAMETER;
    }
  }

  if (CompareMem (&NewData.Config, &mFormData.Config, sizeof (NewData.Config)) == 0) {
    return EFI_SUCCESS;
  }

  Status = StoreConfig (&NewData.Config);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Apply the new settings right away so the effect can be observed on the
  // sensor readings page without rebooting.
  //
  ApplyChangedFans (&NewData.Config, &mFormData.Config);
  CopyMem (&mFormData.Config, &NewData.Config, sizeof (mFormData.Config));

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
Nct6687dHwmCallback (
  IN     CONST EFI_HII_CONFIG_ACCESS_PROTOCOL  *This,
  IN     EFI_BROWSER_ACTION                    Action,
  IN     EFI_QUESTION_ID                       QuestionId,
  IN     UINT8                                 Type,
  IN OUT EFI_IFR_TYPE_VALUE                    *Value,
  OUT    EFI_BROWSER_ACTION_REQUEST            *ActionRequest
  )
{
  UINT8   *Default;
  UINT16  Reading;

  if (Value == NULL) {
    return EFI_UNSUPPORTED;
  }

  switch (Action) {
    case EFI_BROWSER_ACTION_RETRIEVE:
      if (EFI_ERROR (ReadSensorQuestion (QuestionId, &Reading))) {
        return EFI_UNSUPPORTED;
      }

      Value->u16 = Reading;
      return EFI_SUCCESS;

    case EFI_BROWSER_ACTION_DEFAULT_STANDARD:
    case EFI_BROWSER_ACTION_DEFAULT_MANUFACTURING:
      //
      // Defaults differ per board and per fan, so they cannot be expressed
      // in VFR.
      //
      Default = FanQuestionField (&mDefaults, QuestionId);
      if (Default == NULL) {
        return EFI_UNSUPPORTED;
      }

      Value->u8 = *Default;
      return EFI_SUCCESS;

    default:
      return EFI_UNSUPPORTED;
  }
}

STATIC EFI_HII_CONFIG_ACCESS_PROTOCOL  mConfigAccess = {
  Nct6687dHwmExtractConfig,
  Nct6687dHwmRouteConfig,
  Nct6687dHwmCallback
};

/**
  Replace the placeholder labels with the board specific ones.
**/
STATIC
VOID
UpdateStrings (
  IN CONST CHAR8  *BoardName,
  IN UINT16       ChipId
  )
{
  CHAR16  Buffer[128];
  UINTN   Index;

  UnicodeSPrint (Buffer, sizeof (Buffer), L"%a", BoardName);
  HiiSetString (mHiiHandle, STRING_TOKEN (STR_BOARD_VALUE), Buffer, NULL);

  UnicodeSPrint (Buffer, sizeof (Buffer), L"NCT6687D (ID 0x%04X)", ChipId);
  HiiSetString (mHiiHandle, STRING_TOKEN (STR_CHIP_VALUE), Buffer, NULL);

  UnicodeSPrint (
    Buffer,
    sizeof (Buffer),
    L"%d.%d",
    Nct6687dEcRead (mEcBase, FW_VER0_REG),
    Nct6687dEcRead (mEcBase, FW_VER1_REG)
    );
  HiiSetString (mHiiHandle, STRING_TOKEN (STR_EC_FW_VERSION_VALUE), Buffer, NULL);

  //
  // Plain binary values, the year counts from 2000 (as in coreboot and the
  // Linux nct6687 driver).
  //
  UnicodeSPrint (
    Buffer,
    sizeof (Buffer),
    L"%04d-%02d-%02d",
    2000 + Nct6687dEcRead (mEcBase, FW_BUILD_YEAR_REG),
    Nct6687dEcRead (mEcBase, FW_BUILD_MONTH_REG),
    Nct6687dEcRead (mEcBase, FW_BUILD_DAY_REG)
    );
  HiiSetString (mHiiHandle, STRING_TOKEN (STR_EC_FW_DATE_VALUE), Buffer, NULL);

  for (Index = 0; Index < mBoard->NumFans; Index++) {
    HiiSetString (mHiiHandle, mFanNameStr[Index], (EFI_STRING)mBoard->Fans[Index].Label, NULL);
  }

  for (Index = 0; Index < mBoard->NumTemps; Index++) {
    HiiSetString (mHiiHandle, mTempNameStr[Index], (EFI_STRING)mBoard->Temps[Index].Label, NULL);
  }

  for (Index = 0; Index < mBoard->NumVolts; Index++) {
    HiiSetString (mHiiHandle, mVoltNameStr[Index], (EFI_STRING)mBoard->Volts[Index].Label, NULL);
  }
}

/**
  Warn if coreboot programmed a different sensor layout than the profile
  expects, which means the profile is out of sync with the devicetree.
**/
STATIC
VOID
CheckSensorLayout (
  VOID
  )
{
  UINTN                          Index;
  CONST NCT6687D_SENSOR_PROFILE  *Sensor;
  UINT8                          Source;

  for (Index = 0; Index < mBoard->NumTemps + mBoard->NumVolts; Index++) {
    Sensor = (Index < mBoard->NumTemps) ? &mBoard->Temps[Index] :
             &mBoard->Volts[Index - mBoard->NumTemps];
    Source = Nct6687dEcRead (mEcBase, SENSOR_CFG_REG (Sensor->Slot)) & SENSOR_SRC_SEL_MASK;
    if (Source != Sensor->Source) {
      DEBUG ((
        DEBUG_WARN,
        "NCT6687D: slot %d (%s) has source 0x%02x, expected 0x%02x\n",
        Sensor->Slot,
        Sensor->Label,
        Source,
        Sensor->Source
        ));
    }
  }
}

/**
  Dump the fan input/output configuration and raw tachometer readings of
  all 16 fan inputs, to diagnose fans reported with 0 RPM.
**/
STATIC
VOID
DumpFanState (
  VOID
  )
{
  UINT8  Input;

  DEBUG ((
    DEBUG_INFO,
    "NCT6687D: HWM_CFG=0x%02x FAN_POLL=0x%02x FANIN_ERR=0x%02x%02x FAN_ENGINE_STS=0x%02x\n",
    Nct6687dEcRead (mEcBase, HWM_CONFIG_REG),
    Nct6687dEcRead (mEcBase, FAN_POLLING_RATE_REG),
    Nct6687dEcRead (mEcBase, FANIN_ERROR_STS_REG (0)),
    Nct6687dEcRead (mEcBase, FANIN_ERROR_STS_REG (1)),
    Nct6687dEcRead (mEcBase, FAN_ENGINE_STS_REG)
    ));

  for (Input = 1; Input <= 16; Input++) {
    DEBUG ((
      DEBUG_INFO,
      "NCT6687D: FANIN%d cfg=0x%02x out_cfg=0x%02x rpm=%d\n",
      Input,
      Nct6687dEcRead (mEcBase, FANIN_CFG_REG (Input)),
      (Input <= 8) ? Nct6687dEcRead (mEcBase, FANOUT_CFG_REG (Input)) : 0,
      Nct6687dReadFanRpm (mEcBase, Input - 1)
      ));
  }
}

EFI_STATUS
EFIAPI
Nct6687dHwmDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS   Status;
  CONST CHAR8  *BoardName;
  UINT16       ChipId;
  UINTN        Index;

  BoardName = NULL;
  mBoard    = DetectBoard (&BoardName);
  if (mBoard == NULL) {
    DEBUG ((DEBUG_INFO, "NCT6687D: board not supported by the hardware monitor driver\n"));
    return EFI_UNSUPPORTED;
  }

  if (!Nct6687dDetect (mBoard->SioPort, &ChipId, &mEcBase)) {
    DEBUG ((DEBUG_ERROR, "NCT6687D: chip not found on %a\n", BoardName));
    return EFI_UNSUPPORTED;
  }

  DEBUG ((DEBUG_INFO, "NCT6687D: %a, chip ID 0x%04x, EC at 0x%x\n", BoardName, ChipId, mEcBase));

  Status = gBS->LocateProtocol (&gEfiHiiConfigRoutingProtocolGuid, NULL, (VOID **)&mHiiConfigRouting);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  CheckSensorLayout ();
  DumpFanState ();

  //
  // coreboot normally applied the saved settings already, fix up any fan
  // that does not match them.
  //
  Nct6687dGetDefaultConfig (mBoard, &mDefaults);
  LoadConfig (&mFormData.Config);
  ApplyMismatchedFans (&mFormData.Config);

  for (Index = 0; Index < mBoard->NumFans; Index++) {
    mFormData.FanPresent[Index] = 1;
  }

  for (Index = 0; Index < mBoard->NumTemps; Index++) {
    mFormData.TempPresent[Index] = 1;
  }

  for (Index = 0; Index < mBoard->NumVolts; Index++) {
    mFormData.VoltPresent[Index] = 1;
  }

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &mDriverHandle,
                  &gEfiDevicePathProtocolGuid,
                  &mVendorDevicePath,
                  &gEfiHiiConfigAccessProtocolGuid,
                  &mConfigAccess,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  mHiiHandle = HiiAddPackages (
                 &mFormsetGuid,
                 mDriverHandle,
                 Nct6687dHwmVfrBin,
                 Nct6687dHwmDxeStrings,
                 NULL
                 );
  if (mHiiHandle == NULL) {
    gBS->UninstallMultipleProtocolInterfaces (
           mDriverHandle,
           &gEfiDevicePathProtocolGuid,
           &mVendorDevicePath,
           &gEfiHiiConfigAccessProtocolGuid,
           &mConfigAccess,
           NULL
           );
    return EFI_OUT_OF_RESOURCES;
  }

  UpdateStrings (BoardName, ChipId);

  return EFI_SUCCESS;
}
