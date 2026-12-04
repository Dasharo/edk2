/** @file
  A library for providing services related to Dasharo-specific EFI variables.

  Copyright (c) 2024, 3mdeb Sp. z o.o. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "Library/DasharoVariablesLib.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/TpmMeasurementLib.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include <DasharoOptions.h>

// PCR number for Dasharo variables.
#define DASHARO_VAR_PCR  1

// Event type for Dasharo variables.
#define EV_DASHARO_VAR  0x00DA0000

// Description of a single variable.
typedef struct {
  // Default value.
  DASHARO_VAR_DATA  Data;  // Value for the variable.
  UINTN             Size;  // Number of bytes of Data actually used.

  UINT32  Attributes;  // EFI variable attributes for this variable.
} VAR_INFO;

typedef struct {
   CHAR16   *Name;
   BOOLEAN  Condition;
} AUTO_VARIABLE;

// Variables in gDasharoSystemFeaturesGuid namespace that are not measured.
// They hold platform state rather than user configuration and are written by
// coreboot or by the firmware itself after the first boot (coreboot can't
// write to an uninitialized SMMSTORE), so measuring them would make PCR values
// depend on the boot history instead of the configuration.
STATIC CHAR16 *CONST  mUnmeasuredVariables[] = {
  DASHARO_VAR_DESCRIPTOR_WRITEABLE,
  DASHARO_VAR_ME_REGION_WRITEABLE,
  DASHARO_VAR_SMBIOS_UUID,
  DASHARO_VAR_SMBIOS_SN,
};

// List of Dasharo EFI variables in gDasharoSystemFeaturesGuid namespace that
// are created if missing. Each variable should have a FixedAtBuild PCD which
// controls the visibility/activity of the variable in the project and must be
// used to determine whether the variable should be created or not.

STATIC CONST AUTO_VARIABLE mAutoCreatedVariables[] = {
  { DASHARO_VAR_BATTERY_CONFIG, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowBatteryThresholds) },
  { DASHARO_VAR_BOOT_MANAGER_ENABLED, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdDasharoEnterprise) },
  { DASHARO_VAR_CPU_THROTTLING_OFFSET, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdShowCpuThrottlingThreshold) },
  { DASHARO_VAR_CUSTOM_FAN_CURVE, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowFanCurve) && FixedPcdGetBool (PcdPowerMenuCustomFanCurve)},
  { DASHARO_VAR_ENABLE_CAMERA, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdSecurityShowCameraOption) },
  { DASHARO_VAR_ENABLE_WIFI_BT, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdSecurityShowWiFiBtOption) },
  { DASHARO_VAR_FAN_CURVE_OPTION, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowFanCurve) },
  { DASHARO_VAR_FAN_CURVE_OPTION2, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowFanCurve) },
  { DASHARO_VAR_IOMMU_CONFIG, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdShowIommuOptions) },
  { DASHARO_VAR_LOCK_BIOS, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdShowLockBios) },
  { DASHARO_VAR_MEMORY_PROFILE, FixedPcdGetBool (PcdShowMemoryMenu) && FixedPcdGetBool (PcdShowMemorySpdProfileOption) },
  { DASHARO_VAR_IBECC, FixedPcdGetBool (PcdShowMemoryMenu) && FixedPcdGetBool (PcdShowMemoryIbeccOption) },
  { DASHARO_VAR_ME_MODE, FixedPcdGetBool (PcdShowIntelMeMenu) },
  { DASHARO_VAR_NETWORK_BOOT, FixedPcdGetBool (PcdShowNetworkMenu) },
  { DASHARO_VAR_OPTION_ROM_POLICY, FixedPcdGetBool (PcdShowPciMenu) },
  { DASHARO_VAR_PCIE_BIFURCATION, FixedPcdGetBool (PcdPciMenuShowBifurcation) },
  { DASHARO_VAR_POWER_FAILURE_STATE, FixedPcdGetBool (PcdShowPowerMenu) && (FixedPcdGet8 (PcdDefaultPowerFailureState) != DASHARO_POWER_FAILURE_STATE_HIDDEN) },
  { DASHARO_VAR_PS2_CONTROLLER, FixedPcdGetBool (PcdShowChipsetMenu) && FixedPcdGetBool (PcdShowPs2Option) },
  { DASHARO_VAR_RESIZEABLE_BARS_ENABLED, FixedPcdGetBool (PcdShowPciMenu) && FixedPcdGetBool (PcdPciMenuShowResizeableBars) },
  { DASHARO_VAR_SERIAL_REDIRECTION, FixedPcdGetBool (PcdShowSerialPortMenu) },
  { DASHARO_VAR_SERIAL_REDIRECTION2, FixedPcdGetBool (PcdShowSerialPortMenu) && FixedPcdGetBool (PcdHave2ndUart) },
  { DASHARO_VAR_SERIAL_PORT_ENABLE, FixedPcdGetBool (PcdShowSerialPortMenu) && FixedPcdGetBool (PcdSerialPortToggleEnabled) },
  { DASHARO_VAR_SERIAL_PORT2_ENABLE, FixedPcdGetBool (PcdShowSerialPortMenu) && FixedPcdGetBool (PcdSerialPortToggleEnabled) && FixedPcdGetBool (PcdHave2ndUart) },
  { DASHARO_VAR_SLEEP_TYPE, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowSleepType) },
  { DASHARO_VAR_SMM_BWP, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdShowSmmBwp) },
  { DASHARO_VAR_USB_MASS_STORAGE, FixedPcdGetBool (PcdShowUsbMenu) },
  { DASHARO_VAR_USB_STACK, FixedPcdGetBool (PcdShowUsbMenu) },
  { DASHARO_VAR_WATCHDOG, FixedPcdGetBool (PcdShowChipsetMenu) && FixedPcdGetBool (PcdShowOcWdtOptions) },
  { DASHARO_VAR_SMALL_CORE_ACTIVE_COUNT, FixedPcdGetBool (PcdShowCpuMenu) && FixedPcdGetBool (PcdShowCpuCoreDisable) },
  { DASHARO_VAR_CORE_ACTIVE_COUNT, FixedPcdGetBool (PcdShowCpuMenu) && FixedPcdGetBool (PcdShowCpuCoreDisable) },
  { DASHARO_VAR_HYPER_THREADING, FixedPcdGetBool (PcdShowCpuMenu) && FixedPcdGetBool (PcdShowCpuHyperThreading) },
  { DASHARO_VAR_QUIET_BOOT, FixedPcdGetBool (PcdQuietBootFeatureEnabled) },
  { DASHARO_VAR_FAST_BOOT,  FixedPcdGetBool (PcdFastBootFeatureEnabled) },
  { DASHARO_VAR_USB_PORT_POWER, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowUsbPowerOption) },
  { DASHARO_VAR_DGPU_STATE, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowDGPUPowerOption) },
  { DASHARO_VAR_STM, FixedPcdGetBool (PcdShowSecurityMenu) && FixedPcdGetBool (PcdShowSecurityStmOption) },
  { DASHARO_VAR_RENDER_STANDBY, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowRenderStandbyOption) },
  { DASHARO_VAR_BATTERY_BOOST, FixedPcdGetBool (PcdShowPowerMenu) && FixedPcdGetBool (PcdPowerMenuShowBatteryBoostOption) },
};

/**
  Produce a default value for a specified variable.

  @param VarName  Name of the variable.

  @retval Default value and its length which is zero for unknown variable name.
**/
STATIC
VAR_INFO
GetVariableInfo (
  CHAR16  *VarName
  )
{
  VAR_INFO          Value;
  DASHARO_VAR_DATA  Data;
  UINTN             Size;
  UINTN             Index;
  UINT32            ExtraAttrs;

  SetMem (&Data, sizeof (Data), 0);
  Size = 0;
  ExtraAttrs = 0;

  if (StrCmp (VarName, DASHARO_VAR_BATTERY_CONFIG) == 0) {
    Data.Battery.StartThreshold = DASHARO_BATTERY_STANDARD_START_THRESHOLD;
    Data.Battery.StopThreshold = DASHARO_BATTERY_STANDARD_STOP_THRESHOLD;
    Size = sizeof (Data.Battery);
  } else if (StrCmp (VarName, DASHARO_VAR_BOOT_MANAGER_ENABLED) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_CPU_THROTTLING_OFFSET) == 0) {
    Data.Uint8 = FixedPcdGet8 (PcdCpuThrottlingOffsetDefault);
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_CUSTOM_FAN_CURVE) == 0) {
    // Starting point for editing
    Data.FanCurves.Fans[0].PointCount = 4;
    Data.FanCurves.Fans[0].Points[0].Temp = 0;   Data.FanCurves.Fans[0].Points[0].Duty = 20;
    Data.FanCurves.Fans[0].Points[1].Temp = 70;  Data.FanCurves.Fans[0].Points[1].Duty = 25;
    Data.FanCurves.Fans[0].Points[2].Temp = 85;  Data.FanCurves.Fans[0].Points[2].Duty = 45;
    Data.FanCurves.Fans[0].Points[3].Temp = 95;  Data.FanCurves.Fans[0].Points[3].Duty = 100;
    for (Index = 1; Index < DASHARO_FAN_CURVE_MAX_FANS; Index++) {
      Data.FanCurves.Fans[Index] = Data.FanCurves.Fans[0];
    }
    Size = sizeof (Data.FanCurves);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_ENABLE_CAMERA) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_ENABLE_WIFI_BT) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_FAN_CURVE_OPTION) == 0) {
    Data.Uint8 = DASHARO_FAN_CURVE_OPTION_SILENT;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_FAN_CURVE_OPTION2) == 0) {
    Size = sizeof (Data.Uint8);
    if (EFI_ERROR (gRT->GetVariable (
                          DASHARO_VAR_FAN_CURVE_OPTION,
                          &gDasharoSystemFeaturesGuid,
                          NULL,
                          &Size,
                          &Data.Uint8
                          ))) {
      Data.Uint8 = DASHARO_FAN_CURVE_OPTION_SILENT;
    }
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_IOMMU_CONFIG) == 0) {
    Data.Iommu.IommuEnable = FixedPcdGetBool (PcdIommuDefaultState);
    Data.Iommu.IommuHandoff = FixedPcdGetBool (PcdIommuDefaultState);
    Size = sizeof (Data.Iommu);
  } else if (StrCmp (VarName, DASHARO_VAR_LOCK_BIOS) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_MEMORY_PROFILE) == 0) {
    Data.Uint8 = DASHARO_MEMORY_PROFILE_JEDEC;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_IBECC) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_ME_MODE) == 0) {
    Data.Uint8 = FixedPcdGet8 (PcdIntelMeDefaultState);
    Size = sizeof (Data.Uint8);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_NETWORK_BOOT) == 0) {
    Data.Boolean = FixedPcdGetBool (PcdDefaultNetworkBootEnable);
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_OPTION_ROM_POLICY) == 0) {
    Data.Uint8 = FixedPcdGetBool (PcdLoadOptionRoms)
      ? DASHARO_OPTION_ROM_POLICY_ENABLE_ALL
      : DASHARO_OPTION_ROM_POLICY_DISABLE_ALL;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_PCIE_BIFURCATION) == 0) {
    Data.Uint8 = DASHARO_PCIE_BIFURCATION_1X4;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_POWER_FAILURE_STATE) == 0) {
    Data.Uint8 = FixedPcdGet8 (PcdDefaultPowerFailureState);
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_PS2_CONTROLLER) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_RESIZEABLE_BARS_ENABLED) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_SERIAL_REDIRECTION) == 0) {
    Data.Boolean = FixedPcdGetBool (PcdSerialRedirectionDefaultState);
    Size = sizeof (Data.Boolean);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_SERIAL_REDIRECTION2) == 0) {
    Data.Boolean = FixedPcdGetBool (PcdHave2ndUart) ? FixedPcdGetBool (PcdSerialRedirection2DefaultState) : FALSE;
    Size = sizeof (Data.Boolean);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_SERIAL_PORT_ENABLE) == 0 ||
             StrCmp (VarName, DASHARO_VAR_SERIAL_PORT2_ENABLE) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_SLEEP_TYPE) == 0) {
    Data.Uint8 = FixedPcdGetBool (PcdSleepTypeDefaultS3) ? DASHARO_SLEEP_TYPE_S3 : DASHARO_SLEEP_TYPE_S0IX;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_SMM_BWP) == 0) {
    Data.Boolean = FixedPcdGetBool (PcdSmmBwpDefaultState);
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_USB_MASS_STORAGE) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_USB_STACK) == 0) {
    Data.Boolean = TRUE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_WATCHDOG) == 0) {
    Data.Watchdog.WatchdogEnable = FixedPcdGetBool (PcdOcWdtEnableDefault);
    Data.Watchdog.WatchdogTimeout = FixedPcdGet16 (PcdOcWdtTimeoutDefault);
    Size = sizeof (Data.Watchdog);
  } else if (StrCmp (VarName, DASHARO_VAR_WATCHDOG_AVAILABLE) == 0) {
    Data.Boolean = FixedPcdGetBool (PcdShowOcWdtOptions);
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_SMALL_CORE_ACTIVE_COUNT) == 0) {
    Data.Uint8 = DASHARO_CPU_CORES_ENABLE_ALL;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_CORE_ACTIVE_COUNT) == 0) {
    Data.Uint8 = DASHARO_CPU_CORES_ENABLE_ALL;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_HYPER_THREADING) == 0) {
    Data.Boolean = FixedPcdGetBool (PcdCpuHyperThreadingDefault);
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_QUIET_BOOT) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_FAST_BOOT) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_USB_PORT_POWER) == 0) {
    Data.Uint8 = DASHARO_USB_POWER_ON_WHEN_POWERED;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_DGPU_STATE) == 0) {
    Data.Uint8 = DASHARO_DGPU_ENABLED;
    Size = sizeof (Data.Uint8);
  } else if (StrCmp (VarName, DASHARO_VAR_STM) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
  } else if (StrCmp (VarName, DASHARO_VAR_RENDER_STANDBY) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
    ExtraAttrs = EFI_VARIABLE_RUNTIME_ACCESS;
  } else if (StrCmp (VarName, DASHARO_VAR_BATTERY_BOOST) == 0) {
    Data.Boolean = FALSE;
    Size = sizeof (Data.Boolean);
  } else {
    DEBUG ((EFI_D_ERROR, "%a(): Unknown variable: %s.\n", __FUNCTION__, VarName));
    ASSERT ((0 && "No default value set for a variable."));
  }

  Value.Data = Data;
  Value.Size = Size;
  Value.Attributes = EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_NON_VOLATILE | ExtraAttrs;

  return Value;
}

DASHARO_VAR_DATA
EFIAPI
DasharoGetVariableDefault (
  CHAR16  *VarName
  )
{
  VAR_INFO  VarInfo;

  VarInfo = GetVariableInfo (VarName);
  if (VarInfo.Size == 0) {
    DEBUG ((EFI_D_VERBOSE, "%a(): Failed to look up default for %s.\n", __FUNCTION__, VarName));
  }

  return VarInfo.Data;
}

BOOLEAN
EFIAPI
DasharoIsSerialPortEnabled (
  IN UINTN  PortNumber
  )
{
  EFI_STATUS  Status;
  BOOLEAN     Enabled;
  UINTN       VarSize;

  if (!FixedPcdGetBool (PcdSerialPortToggleEnabled)) {
    return TRUE;
  }

  VarSize = sizeof (Enabled);
  Status = gRT->GetVariable (
             PortNumber == 1 ? DASHARO_VAR_SERIAL_PORT2_ENABLE : DASHARO_VAR_SERIAL_PORT_ENABLE,
             &gDasharoSystemFeaturesGuid,
             NULL,
             &VarSize,
             &Enabled
             );
  if (EFI_ERROR (Status) || VarSize != sizeof (Enabled)) {
    return TRUE;
  }

  return Enabled;
}

UINT32
EFIAPI
DasharoGetVariableAttributes (
  CHAR16  *VarName
  )
{
  VAR_INFO  VarInfo;

  VarInfo = GetVariableInfo (VarName);
  if (VarInfo.Size == 0) {
    DEBUG ((EFI_D_VERBOSE, "%a(): Failed to look up attributes of %s.\n", __FUNCTION__, VarName));
  }

  return VarInfo.Attributes;
}

/**
  Reset a single Dasharo EFI variable to its default value.

  @param VarName  Name of the variable to reset.

  @retval RETURN_SUCCESS  Successfully measured all variables.
**/
STATIC
EFI_STATUS
ResetVariable (
  CHAR16 *VarName
  )
{
  EFI_STATUS  Status;
  VAR_INFO    VarInfo;

  VarInfo = GetVariableInfo (VarName);
  if (VarInfo.Size == 0)
    return EFI_NOT_FOUND;

  Status = gRT->SetVariable (
      VarName,
      &gDasharoSystemFeaturesGuid,
      VarInfo.Attributes,
      VarInfo.Size,
      &VarInfo.Data
      );

  return Status;
}

/**
  Check whether a specified variable exists and create it if it doesn't.

  The variable is created with a default value.

  @param VarName  Name of the variable to initialize.
**/
STATIC
VOID
InitVariable (
  CHAR16  *VarName
  )
{
  EFI_STATUS  Status;
  UINTN       BufferSize;
  UINT32      Attributes;
  VOID        *VariableData;

  BufferSize = 0;
  Status = gRT->GetVariable (
      VarName,
      &gDasharoSystemFeaturesGuid,
      &Attributes,
      &BufferSize,
      NULL
      );

  if (Status == EFI_NOT_FOUND) {
    Status = ResetVariable (VarName);
    ASSERT_EFI_ERROR (Status);
  } else if (Status == EFI_BUFFER_TOO_SMALL && Attributes != DasharoGetVariableAttributes(VarName)) {
    // Re-create variable with proper attributes if they don't match, preserving
    // the value.
    VariableData = AllocateZeroPool (BufferSize);
    ASSERT (VariableData != NULL);

    Status = gRT->GetVariable (
        VarName,
        &gDasharoSystemFeaturesGuid,
        0,
        &BufferSize,
        VariableData
    );
    ASSERT_EFI_ERROR (Status);

    Status = gRT->SetVariable (
        VarName,
        &gDasharoSystemFeaturesGuid,
        0,
        0,
        NULL
    );
    ASSERT_EFI_ERROR(Status);

    Status = gRT->SetVariable (
        VarName,
        &gDasharoSystemFeaturesGuid,
        DasharoGetVariableAttributes(VarName),
        BufferSize,
        VariableData
    );
    ASSERT_EFI_ERROR(Status);

    FreePool (VariableData);
  }
}

/**
  Measure a single variable into DASHARO_VAR_PCR with EV_DASHARO_VAR event type.

  @param VarName  Name of the variable.
  @param Vendor   Namespace of the variable.

  @retval EFI_SUCCESS  If the variable was read and measured without errors.
  @retval EFI_OUT_OF_RESOURCES  On memory allocation failure.
**/
STATIC
EFI_STATUS
MeasureVariable (
  CHAR16    *VarName,
  EFI_GUID  *Vendor
  )
{
  EFI_STATUS  Status;
  UINTN       PrefixSize;
  VOID        *VarData;
  UINTN       VarSize;
  CHAR8       *EventData;

  DEBUG ((EFI_D_VERBOSE, "%a(): %g:%s.\r\n", __FUNCTION__, Vendor, VarName));

  PrefixSize = StrLen (VarName) + 1;

  Status = GetVariable2 (VarName, Vendor, &VarData, &VarSize);
  ASSERT_EFI_ERROR (Status);

  EventData = AllocatePool (PrefixSize + VarSize);
  if (EventData == NULL) {
    FreePool (VarData);
    return EFI_OUT_OF_RESOURCES;
  }

  UnicodeStrToAsciiStrS (VarName, EventData, PrefixSize);
  CopyMem (EventData + PrefixSize, VarData, VarSize);

  Status = TpmMeasureAndLogData (
      DASHARO_VAR_PCR,
      EV_DASHARO_VAR,
      EventData,
      PrefixSize + VarSize,
      VarData,
      VarSize
      );

  FreePool (EventData);
  FreePool (VarData);

  return Status;
}

/**
  A comparison function for sorting an array of variable names.

  @param Buffer1  Pointer to pointer of the first variable name.
  @param Buffer2  Pointer to pointer of the second variable name.

  @retval <0  The first variable name is less than the second one.
  @retval =0  The names are equal.
  @retval >0  The first variable name is greater than the second one.
**/
STATIC
INTN
EFIAPI
CompareVariableNames (
  IN CONST VOID  *Buffer1,
  IN CONST VOID  *Buffer2
  )
{
  return StrCmp (*(CONST CHAR16 **) Buffer1, *(CONST CHAR16 **) Buffer2);
}

/**
  Check whether a variable should be skipped when measuring Dasharo variables.

  @param VarName  Name of the variable.
  @param Vendor   Namespace of the variable.

  @retval TRUE   The variable is on the mUnmeasuredVariables list.
  @retval FALSE  The variable should be measured.
**/
STATIC
BOOLEAN
IsUnmeasuredVariable (
  CONST CHAR16    *VarName,
  CONST EFI_GUID  *Vendor
  )
{
  UINTN  Index;

  if (!CompareGuid (Vendor, &gDasharoSystemFeaturesGuid))
    return FALSE;

  for (Index = 0; Index < ARRAY_SIZE (mUnmeasuredVariables); Index++) {
    if (StrCmp (VarName, mUnmeasuredVariables[Index]) == 0)
      return TRUE;
  }

  return FALSE;
}

/**
  Measures single all existing variables with the specified GUID.

  @param Vendor   Namespace of the variable.

  @retval EFI_SUCCESS  If the variable was read and measured without errors.
**/
STATIC
EFI_STATUS
MeasureVariables (
  EFI_GUID  *Vendor
  )
{
  EFI_STATUS  Status;
  CHAR16      *Name;
  CHAR16      *NewBuf;
  UINTN       MaxNameSize;
  UINTN       NameSize;
  EFI_GUID    Guid;
  CHAR16      **Names;
  UINTN       NameCount;
  CHAR16      SortBuf;
  UINTN       MaxNameCount;
  UINTN       Index;

  MaxNameSize = 32 * sizeof (CHAR16);
  Name = AllocateZeroPool (MaxNameSize);
  if (Name == NULL)
    return EFI_OUT_OF_RESOURCES;

  MaxNameCount = 32;
  NameCount = 0;
  Names = AllocatePool (MaxNameCount * sizeof (*Names));
  if (Names == NULL) {
    FreePool(Name);
    return EFI_OUT_OF_RESOURCES;
  }

  while (TRUE) {
    NameSize = MaxNameSize;
    Status = gRT->GetNextVariableName (&NameSize, Name, &Guid);
    if (Status == EFI_BUFFER_TOO_SMALL) {
      NewBuf = AllocatePool (NameSize);
      if (NewBuf == NULL) {
        Status = EFI_OUT_OF_RESOURCES;
        break;
      }

      StrnCpyS (NewBuf, NameSize / sizeof (CHAR16), Name, MaxNameSize / sizeof (CHAR16));
      FreePool (Name);

      Name = NewBuf;
      MaxNameSize = NameSize;

      Status = gRT->GetNextVariableName (&NameSize, Name, &Guid);
    }

    if (Status == EFI_NOT_FOUND) {
      Status = EFI_SUCCESS;
      break;
    }

    if (EFI_ERROR (Status))
      break;

    if (!CompareGuid (&Guid, Vendor))
      continue;

    if (IsUnmeasuredVariable (Name, &Guid))
      continue;

    if (NameCount == MaxNameCount - 1) {
      Names = ReallocatePool (
          MaxNameCount * sizeof (*Names),
          2 * MaxNameCount * sizeof (*Names),
          Names
          );
      if (Names == NULL) {
        Status = EFI_OUT_OF_RESOURCES;
        break;
      }

      MaxNameCount *= 2;
    }

    Names[NameCount] = AllocateCopyPool (NameSize, Name);
    if (Names[NameCount] == NULL) {
      Status = EFI_OUT_OF_RESOURCES;
      break;
    }

    NameCount++;
  }

  if (Status == EFI_SUCCESS) {
    //
    // Achieve predictable ordering of variables by sorting them by name within
    // a particular vendor.
    //
    QuickSort (
        Names,
        NameCount,
        sizeof (*Names),
        CompareVariableNames,
        &SortBuf
        );

    for (Index = 0; Index < NameCount; Index++) {
      Status = MeasureVariable (Names[Index], Vendor);
      if (EFI_ERROR (Status)) {
        DEBUG ((EFI_D_WARN, "%a(): Failed to measure variable: %g:%s.\n",
                __FUNCTION__, Vendor, Name));
      }
    }
  }

  for (Index = 0; Index < NameCount; Index++)
    FreePool (Names[Index]);

  FreePool (Name);
  FreePool (Names);
  return Status;
}

EFI_STATUS
EFIAPI
DasharoMeasureVariables (
  VOID
  )
{
  EFI_STATUS  Status;

  Status = MeasureVariables (&gDasharoSystemFeaturesGuid);
  if (Status == EFI_SUCCESS)
    Status = MeasureVariables (&gApuConfigurationFormsetGuid);

  return Status;
}

/**
  Enable firmware update mode (FUM) for the next boot.

  @retval RETURN_SUCCESS  FUM was successfully enabled.
**/
EFI_STATUS
EFIAPI
DasharoEnableFUM (
  VOID
  )
{
  EFI_STATUS  Status;
  BOOLEAN     Enable;

  Enable = TRUE;
  Status = gRT->SetVariable (
      DASHARO_VAR_FIRMWARE_UPDATE_MODE_REQUEST,
      &gDasharoSystemFeaturesGuid,
      DASHARO_FUM_REQUEST_ATTRIBUTES,
      sizeof (Enable),
      &Enable
      );

  return Status;
}

/**
  Check whether capsule updates which survive a warm system reset are permitted
  by current configuration.

  @retval TRUE   Persistent capsules can be accepted by UpdateCapsule().
  @retval FALSE  UpdateCapsule() must fail with an error for such a capsule.
**/
BOOLEAN
EFIAPI
DasharoCapsulesCanPersistAcrossReset (
  VOID
  )
{
  EFI_STATUS  Status;
  UINT8       MeMode, DescriptorWriteable;
  UINTN       VarSize;

  //
  // Assuming there is no ME if the corresponding menu is not enabled.
  //
  if (!FixedPcdGetBool (PcdShowIntelMeMenu)) {
    return TRUE;
  }

  //
  // Guard against variable's value obviously lying about the state.
  //
  if (!FixedPcdGetBool (PcdIntelMeHapAvailable)) {
    return FALSE;
  }

  //
  // If the descriptor is locked, we'll only be updating the BIOS region, so ME
  // state is irrelevant.
  //
  VarSize = sizeof (DescriptorWriteable);
  Status = gRT->GetVariable (
      DASHARO_VAR_DESCRIPTOR_WRITEABLE,
      &gDasharoSystemFeaturesGuid,
      NULL,
      &VarSize,
      &DescriptorWriteable
      );

  if (!EFI_ERROR (Status) && !DescriptorWriteable) {
    return TRUE;
  }

  MeMode = DASHARO_ME_MODE_ENABLE;
  VarSize = sizeof (MeMode);

  Status = gRT->GetVariable (
      DASHARO_VAR_ME_MODE,
      &gDasharoSystemFeaturesGuid,
      NULL,
      &VarSize,
      &MeMode
      );
  ASSERT_EFI_ERROR (Status);

  //
  // HAP-disabled ME doesn't do anything, including writing to system flash,
  // which is what we need for a firmware update that relies on a warm reset.
  // coreboot assumes that HECI/soft-disabled state of ME isn't as good as
  // HMRFPO and switches to HMRFPO doing a global reset which loses in-RAM
  // capsules.
  //
  // Checking variable's value should be enough, if somebody manually set it to
  // an invalid value, the update there will be a reboot without a capsule
  // update.  A more reliable solution would be to pass this information from
  // coreboot.
  //
  if (MeMode != DASHARO_ME_MODE_DISABLE_HAP) {
    //
    // Print() must not be called when gST->ConOut is not available (e.g., at
    // runtime phase).
    //
    if (gST->ConOut != NULL)
      Print (L"[FIRMWARE WARNING] Capsule updates are only supported while Intel ME is in HAP mode!\n");
    return FALSE;
  }

  return TRUE;
}

EFI_STATUS
EFIAPI
DasharoVariablesLibConstructor (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  UINTN  Idx;

  // Create Dasharo-specific variables that are missing by initializing
  // them with default values.
  for (Idx = 0; Idx < ARRAY_SIZE (mAutoCreatedVariables); Idx++) {
    if (mAutoCreatedVariables[Idx].Condition)
      InitVariable (mAutoCreatedVariables[Idx].Name);
  }

  return EFI_SUCCESS;
}
